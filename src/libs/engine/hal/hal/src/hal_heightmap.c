/**
 * @file hal_heightmap.c
 * @brief Terrain tile setup and mesh vertex generation.
 *
 * @c hal_SetupHeightmap_582110 decodes one tile's height and colour grids and
 * hides LOD seams by geomorphing the four border lines and the interior.
 * @c hal_GenerateMeshVerts_5837D0 turns the height grid into world positions.
 * The buffers and the LOD / grid-size state are singletons: one tile at a time.
 *
 * Register esi of the original holds the grid size and also serves as scratch.
 * Here @c gridSize is the grid size only; the scratch uses are @c srcColIdx and
 * a direct @c innerHeight[-neighbourOffset] read.
 *
 * Weight tests are fcomp 0.0, test ah,40h, jnz skip: equal OR NaN skips the
 * blend, hence the (w < 0 || w > 0) form. All constants are m32.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "hal/heightmap.h"
#include "hal/types.h"
#include "internal/hal_command_internal.h"

/* ------------------------------------------------------------------ */
/*  One-tile heightmap state                                           */
/* ------------------------------------------------------------------ */

float                   *hal_HeightmapBuf_72B570;
struct hal_mesh_color   *hal_MeshColorBuf_72B564;
struct hal_vertex_float *hal_MeshVertexBuf_72B56C;
uint8_t                  hal_HeightmapLOD_72B568;
uint16_t                 hal_MeshGridSize_72B574;

/* ------------------------------------------------------------------ */
/*  hal_SetupHeightmap_582110                                          */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetupHeightmap_582110(const int8_t               *heightmapData,
                                          const struct hal_color_rgba *colorData,
                                          const uint8_t              *edgeLOD,
                                          const float                *blendWeights,
                                          uint8_t                     colorLOD,
                                          uint16_t                    tileSize)
{
    int tileRowStride;
    int tileMax;
    float *heightOut;
    uint16_t gridSize;
    int sampleStep;
    int col;
    int srcCol;
    bool v13;
    bool v15;
    struct hal_mesh_color *colorOut;
    const struct hal_color_rgba *colorSrc;
    int colorCol;
    int colorSrcCol;
    int colorIndex;
    int channelR;
    int channelA;
    const uint8_t *lodBytes;
    struct hal_mesh_color *topMidColor;
    float *topMidHeight;
    int topMidCol;
    double topMidSum;
    const float *weights;
    int topQuadCol;
    float *topQuadHeight;
    struct hal_mesh_color *topQuadColor;
    float *topMorphHeight;
    struct hal_mesh_color *topMorphColor;
    int topMorphCol;
    double topMorphSum;
    int lastRowBase;
    float *bottomMidHeight;
    struct hal_mesh_color *bottomMidColor;
    int bottomMidCol;
    double bottomMidSum;
    int bottomQuadCol;
    int bottomQuadIndex;
    double bottomQuarterTerm;
    float *bottomQuadHeight;
    struct hal_mesh_color *bottomQuadColor;
    int bottomMorphIndex;
    float *bottomMorphHeight;
    struct hal_mesh_color *bottomMorphColor;
    int bottomMorphCol;
    double bottomMorphSum;
    int leftMidStride;
    float *leftMidHeight;
    struct hal_mesh_color *leftMidColor;
    int leftMidRow;
    int leftRows3;
    int leftRows3Floats;
    int leftRows2Floats;
    int leftQuadIndex;
    float *leftQuadHeight;
    struct hal_mesh_color *leftQuadColor;
    int leftMorphStride;
    float *leftMorphHeight;
    struct hal_mesh_color *leftMorphColor;
    int leftMorphRow;
    int rightMidStride;
    int rightMidIndex;
    float *rightMidHeight;
    struct hal_mesh_color *rightMidColor;
    int rightMidRow;
    int rightRows3;
    int rightRows3Floats;
    int rightRows2Floats;
    int rightQuadIndex;
    float *rightQuadHeight;
    struct hal_mesh_color *rightQuadColor;
    int rightMorphStride;
    int rightMorphIndex;
    float *rightMorphHeight;
    struct hal_mesh_color *rightMorphColor;
    int rightMorphRow;
    int innerStride;
    int innerRow;
    int lastCol;
    int innerRowU16;
    int innerIndex;
    float *innerHeight;
    struct hal_mesh_color *innerColor;
    int innerCol;
    int16_t rowIsOdd;
    char colLowByte;
    int neighbourOffset;
    uint16_t srcRow;
    uint16_t colorSrcRow;
    int leftQuadRow;
    int rightQuadRow;
    int innerRowSaved;
    int leftRows2;
    int rightRows2;
    int colorStep;
    int rightColumn;
    int16_t rowIsOddSaved;
    int colorGridSize;
    float topQuadInverse;
    float topMorphInverse;
    float bottomQuadInverse;
    float bottomMorphInverse;
    float leftQuadInverse;
    float leftMorphInverse;
    float rightQuadInverse;
    float rightMorphInverse;
    float innerInverse;
    uint16_t rowCounter;
    uint16_t colorRowCounter;
    float topQuadWeight;
    float topMorphWeight;
    float bottomQuadWeight;
    float bottomMorphWeight;
    float leftQuadWeight;
    float leftMorphWeight;
    float rightQuadWeight;
    float rightMorphWeight;
    float innerWeight;
    int srcColIdx;

    tileRowStride = tileSize;
    tileMax = tileSize - 1;
    hal_HeightmapLOD_72B568 = *edgeLOD;
    heightOut = hal_HeightmapBuf_72B570;
    gridSize = (uint16_t)((tileMax >> *edgeLOD) + 1);
    hal_MeshGridSize_72B574 = gridSize;
    sampleStep = 1 << *edgeLOD;
    rowCounter = 0;
    srcRow = 0;
    if ( gridSize )
    {
        do
        {
            col = 0;
            srcCol = 0;
            if ( gridSize )
            {
                do
                {
                    ++heightOut;
                    srcColIdx = (uint16_t)srcCol;
                    srcCol += sampleStep;
                    ++col;
                    /* Sample read with movsx, fild m32, * m32 1/16, fstp m32: exact. */
                    *(heightOut - 1) = (float)((double)heightmapData[tileRowStride * srcRow + srcColIdx] * 0.0625f);
                }
                while ( (uint16_t)col < hal_MeshGridSize_72B574 );
            }
            v13 = ++rowCounter < gridSize;
            srcRow += (uint16_t)sampleStep;
        }
        while ( v13 );
    }
    v15 = colorLOD <= *edgeLOD;
    colorGridSize = (tileMax >> colorLOD) + 1;
    colorOut = hal_MeshColorBuf_72B564;
    if ( v15 )
    {
        colorStep = 1 << (*edgeLOD - colorLOD);
        colorRowCounter = 0;
        colorSrcRow = 0;
        if ( gridSize )
        {
            do
            {
                colorCol = 0;
                colorSrcCol = 0;
                if ( gridSize )
                {
                    do
                    {
                        colorIndex = colorSrcRow * (uint16_t)colorGridSize + (uint16_t)colorSrcCol;
                        ++colorOut;
                        channelR = colorData[colorIndex].r;
                        colorSrc = &colorData[colorIndex];
                        /* bytes r,g,b,a -> fild m32, fstp m32. Skipped when colorLOD > tile LOD: cells of the previous tile stay. */
                        colorOut[-1].r = (float)channelR;
                        colorOut[-1].g = (float)colorSrc->g;
                        ++colorCol;
                        colorOut[-1].b = (float)colorSrc->b;
                        channelA = colorSrc->a;
                        colorSrcCol += colorStep;
                        colorOut[-1].a = (float)channelA;
                    }
                    while ( (uint16_t)colorCol < hal_MeshGridSize_72B574 );
                }
                v13 = ++colorRowCounter < gridSize;
                colorSrcRow += (uint16_t)colorStep;
            }
            while ( v13 );
        }
    }
    lodBytes = edgeLOD;
    if ( *edgeLOD == edgeLOD[3] )
    {
        weights = blendWeights;
        if ( blendWeights[3] < 0.0f || blendWeights[3] > 0.0f )
        {
            topMorphWeight = blendWeights[3];
            topMorphHeight = hal_HeightmapBuf_72B570 + 1;
            topMorphColor = hal_MeshColorBuf_72B564 + 1;
            topMorphCol = 1;
            topMorphInverse = 1.0f - topMorphWeight;
            if ( gridSize > 1u )
            {
                do
                {
                    topMorphSum = *(topMorphHeight - 1) + topMorphHeight[1];
                    topMorphCol += 2;
                    topMorphHeight += 2;
                    topMorphColor += 2;
                    /* -Z edge, same LOD: odd cells morph to LOD+1. */
                    *(topMorphHeight - 2) = (float)(topMorphSum * 0.5f * topMorphWeight + topMorphInverse * *(topMorphHeight - 2));
                    topMorphColor[-2].r = (topMorphColor[-3].r + topMorphColor[-1].r) * topMorphWeight * 0.5f + topMorphInverse * topMorphColor[-2].r;
                    topMorphColor[-2].g = (topMorphColor[-1].g + topMorphColor[-3].g) * topMorphWeight * 0.5f + topMorphInverse * topMorphColor[-2].g;
                    topMorphColor[-2].b = (topMorphColor[-1].b + topMorphColor[-3].b) * topMorphWeight * 0.5f + topMorphInverse * topMorphColor[-2].b;
                    topMorphColor[-2].a = (topMorphColor[-1].a + topMorphColor[-3].a) * topMorphWeight * 0.5f + topMorphInverse * topMorphColor[-2].a;
                }
                while ( (uint16_t)topMorphCol < hal_MeshGridSize_72B574 );
            }
        }
    }
    else
    {
        topMidColor = hal_MeshColorBuf_72B564 + 1;
        topMidHeight = hal_HeightmapBuf_72B570 + 1;
        topMidCol = 1;
        if ( gridSize > 1u )
        {
            do
            {
                topMidSum = *(topMidHeight - 1) + topMidHeight[1];
                topMidCol += 2;
                topMidHeight += 2;
                topMidColor += 2;
                /* -Z edge, coarser neighbour: odd cells snap to the line between their neighbours. */
                *(topMidHeight - 2) = (float)(topMidSum * 0.5f);
                topMidColor[-2].r = (topMidColor[-3].r + topMidColor[-1].r) * 0.5f;
                topMidColor[-2].g = (topMidColor[-1].g + topMidColor[-3].g) * 0.5f;
                topMidColor[-2].b = (topMidColor[-1].b + topMidColor[-3].b) * 0.5f;
                topMidColor[-2].a = (topMidColor[-1].a + topMidColor[-3].a) * 0.5f;
            }
            while ( (uint16_t)topMidCol < hal_MeshGridSize_72B574 );
        }
        weights = blendWeights;
        if ( blendWeights[3] < 0.0f || blendWeights[3] > 0.0f )
        {
            topQuadCol = 1;
            topQuadWeight = blendWeights[3];
            topQuadInverse = 1.0f - topQuadWeight;
            if ( gridSize > 1u )
            {
                do
                {
                    topQuadHeight = &hal_HeightmapBuf_72B570[(uint16_t)topQuadCol];
                    topQuadColor = &hal_MeshColorBuf_72B564[(uint16_t)topQuadCol];
                    /* -Z edge: cells k, k+1, k+2 follow the neighbour's morph, 3/4, 1/2, 1/4 between k-1 and k+3. N = 3: k+3 is in row 1. */
                    *topQuadHeight = (topQuadHeight[3] * 0.25f + *(topQuadHeight - 1) * 0.75f) * topQuadWeight + topQuadInverse * *topQuadHeight;
                    topQuadColor->r = (topQuadColor[-1].r * 0.75f + topQuadColor[3].r * 0.25f) * topQuadWeight + topQuadInverse * topQuadColor->r;
                    topQuadColor->g = (topQuadColor[3].g * 0.25f + topQuadColor[-1].g * 0.75f) * topQuadWeight + topQuadInverse * topQuadColor->g;
                    topQuadColor->b = (topQuadColor[-1].b * 0.75f + topQuadColor[3].b * 0.25f) * topQuadWeight + topQuadInverse * topQuadColor->b;
                    topQuadColor->a = (topQuadColor[3].a * 0.25f + topQuadColor[-1].a * 0.75f) * topQuadWeight + topQuadInverse * topQuadColor->a;
                    topQuadHeight[1] = (topQuadHeight[3] + *(topQuadHeight - 1)) * 0.5f * topQuadWeight + topQuadInverse * topQuadHeight[1];
                    topQuadColor[1].r = (topQuadColor[-1].r + topQuadColor[3].r) * topQuadWeight * 0.5f + topQuadInverse * topQuadColor[1].r;
                    topQuadColor[1].g = (topQuadColor[3].g + topQuadColor[-1].g) * topQuadWeight * 0.5f + topQuadInverse * topQuadColor[1].g;
                    topQuadColor[1].b = (topQuadColor[-1].b + topQuadColor[3].b) * topQuadWeight * 0.5f + topQuadInverse * topQuadColor[1].b;
                    topQuadColor[1].a = (topQuadColor[3].a + topQuadColor[-1].a) * topQuadWeight * 0.5f + topQuadInverse * topQuadColor[1].a;
                    topQuadHeight[2] = (topQuadHeight[3] * 0.75f + *(topQuadHeight - 1) * 0.25f) * topQuadWeight + topQuadInverse * topQuadHeight[2];
                    topQuadColor[2].r = (topQuadColor[-1].r * 0.25f + topQuadColor[3].r * 0.75f) * topQuadWeight + topQuadInverse * topQuadColor[2].r;
                    topQuadColor[2].g = (topQuadColor[3].g * 0.75f + topQuadColor[-1].g * 0.25f) * topQuadWeight + topQuadInverse * topQuadColor[2].g;
                    topQuadColor[2].b = (topQuadColor[-1].b * 0.25f + topQuadColor[3].b * 0.75f) * topQuadWeight + topQuadInverse * topQuadColor[2].b;
                    topQuadColor[2].a = (topQuadColor[3].a * 0.75f + topQuadColor[-1].a * 0.25f) * topQuadWeight + topQuadInverse * topQuadColor[2].a;
                    topQuadCol += 4;
                }
                while ( (uint16_t)topQuadCol < hal_MeshGridSize_72B574 );
                weights = blendWeights;
                lodBytes = edgeLOD;
            }
        }
    }
    if ( *lodBytes == lodBytes[4] )
    {
        if ( weights[4] < 0.0f || weights[4] > 0.0f )
        {
            bottomMorphWeight = weights[4];
            bottomMorphInverse = 1.0f - bottomMorphWeight;
            bottomMorphIndex = gridSize * (gridSize - 1) + 1;
            bottomMorphHeight = &hal_HeightmapBuf_72B570[bottomMorphIndex];
            bottomMorphColor = &hal_MeshColorBuf_72B564[bottomMorphIndex];
            bottomMorphCol = 1;
            if ( gridSize > 1u )
            {
                do
                {
                    bottomMorphSum = *(bottomMorphHeight - 1) + bottomMorphHeight[1];
                    bottomMorphCol += 2;
                    bottomMorphHeight += 2;
                    bottomMorphColor += 2;
                    /* +Z edge, same LOD. */
                    *(bottomMorphHeight - 2) = (float)(bottomMorphSum * 0.5f * bottomMorphWeight + bottomMorphInverse * *(bottomMorphHeight - 2));
                    bottomMorphColor[-2].r = (bottomMorphColor[-3].r + bottomMorphColor[-1].r) * bottomMorphWeight * 0.5f + bottomMorphInverse * bottomMorphColor[-2].r;
                    bottomMorphColor[-2].g = (bottomMorphColor[-1].g + bottomMorphColor[-3].g) * bottomMorphWeight * 0.5f + bottomMorphInverse * bottomMorphColor[-2].g;
                    bottomMorphColor[-2].b = (bottomMorphColor[-1].b + bottomMorphColor[-3].b) * bottomMorphWeight * 0.5f + bottomMorphInverse * bottomMorphColor[-2].b;
                    bottomMorphColor[-2].a = (bottomMorphColor[-1].a + bottomMorphColor[-3].a) * bottomMorphWeight * 0.5f + bottomMorphInverse * bottomMorphColor[-2].a;
                }
                while ( (uint16_t)bottomMorphCol < hal_MeshGridSize_72B574 );
            }
        }
    }
    else
    {
        lastRowBase = gridSize * (gridSize - 1);
        bottomMidHeight = &hal_HeightmapBuf_72B570[lastRowBase + 1];
        bottomMidColor = &hal_MeshColorBuf_72B564[lastRowBase + 1];
        bottomMidCol = 1;
        if ( gridSize > 1u )
        {
            do
            {
                bottomMidSum = *(bottomMidHeight - 1) + bottomMidHeight[1];
                bottomMidCol += 2;
                bottomMidHeight += 2;
                bottomMidColor += 2;
                /* +Z edge, coarser neighbour: same as -Z on the last row. */
                *(bottomMidHeight - 2) = (float)(bottomMidSum * 0.5f);
                bottomMidColor[-2].r = (bottomMidColor[-3].r + bottomMidColor[-1].r) * 0.5f;
                bottomMidColor[-2].g = (bottomMidColor[-1].g + bottomMidColor[-3].g) * 0.5f;
                bottomMidColor[-2].b = (bottomMidColor[-1].b + bottomMidColor[-3].b) * 0.5f;
                bottomMidColor[-2].a = (bottomMidColor[-1].a + bottomMidColor[-3].a) * 0.5f;
            }
            while ( (uint16_t)bottomMidCol < hal_MeshGridSize_72B574 );
        }
        if ( weights[4] < 0.0f || weights[4] > 0.0f )
        {
            bottomQuadWeight = weights[4];
            bottomQuadCol = 1;
            bottomQuadInverse = 1.0f - bottomQuadWeight;
            if ( gridSize > 1u )
            {
                do
                {
                    bottomQuadIndex = lastRowBase + (uint16_t)bottomQuadCol;
                    bottomQuarterTerm = hal_HeightmapBuf_72B570[bottomQuadIndex + 3] * 0.25f;
                    bottomQuadHeight = &hal_HeightmapBuf_72B570[bottomQuadIndex];
                    bottomQuadColor = &hal_MeshColorBuf_72B564[bottomQuadIndex];
                    /* +Z edge quarter blend: the sum stays in st(0) until fmul weight, no fstp m32 in between. */
                    *bottomQuadHeight = (float)((bottomQuarterTerm + *(bottomQuadHeight - 1) * 0.75f) * bottomQuadWeight + bottomQuadInverse * *bottomQuadHeight);
                    bottomQuadColor->r = (bottomQuadColor[-1].r * 0.75f + bottomQuadColor[3].r * 0.25f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor->r;
                    bottomQuadColor->g = (bottomQuadColor[3].g * 0.25f + bottomQuadColor[-1].g * 0.75f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor->g;
                    bottomQuadColor->b = (bottomQuadColor[-1].b * 0.75f + bottomQuadColor[3].b * 0.25f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor->b;
                    bottomQuadColor->a = (bottomQuadColor[3].a * 0.25f + bottomQuadColor[-1].a * 0.75f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor->a;
                    bottomQuadHeight[1] = (bottomQuadHeight[3] + *(bottomQuadHeight - 1)) * 0.5f * bottomQuadWeight + bottomQuadInverse * bottomQuadHeight[1];
                    bottomQuadColor[1].r = (bottomQuadColor[-1].r + bottomQuadColor[3].r) * bottomQuadWeight * 0.5f + bottomQuadInverse * bottomQuadColor[1].r;
                    bottomQuadColor[1].g = (bottomQuadColor[3].g + bottomQuadColor[-1].g) * bottomQuadWeight * 0.5f + bottomQuadInverse * bottomQuadColor[1].g;
                    bottomQuadColor[1].b = (bottomQuadColor[-1].b + bottomQuadColor[3].b) * bottomQuadWeight * 0.5f + bottomQuadInverse * bottomQuadColor[1].b;
                    bottomQuadColor[1].a = (bottomQuadColor[3].a + bottomQuadColor[-1].a) * bottomQuadWeight * 0.5f + bottomQuadInverse * bottomQuadColor[1].a;
                    bottomQuadHeight[2] = (bottomQuadHeight[3] * 0.75f + *(bottomQuadHeight - 1) * 0.25f) * bottomQuadWeight + bottomQuadInverse * bottomQuadHeight[2];
                    bottomQuadColor[2].r = (bottomQuadColor[-1].r * 0.25f + bottomQuadColor[3].r * 0.75f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor[2].r;
                    bottomQuadColor[2].g = (bottomQuadColor[3].g * 0.75f + bottomQuadColor[-1].g * 0.25f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor[2].g;
                    bottomQuadColor[2].b = (bottomQuadColor[-1].b * 0.25f + bottomQuadColor[3].b * 0.75f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor[2].b;
                    bottomQuadColor[2].a = (bottomQuadColor[3].a * 0.75f + bottomQuadColor[-1].a * 0.25f) * bottomQuadWeight + bottomQuadInverse * bottomQuadColor[2].a;
                    bottomQuadCol += 4;
                }
                while ( (uint16_t)bottomQuadCol < hal_MeshGridSize_72B574 );
                weights = blendWeights;
                lodBytes = edgeLOD;
            }
        }
    }
    if ( *lodBytes == lodBytes[1] )
    {
        if ( weights[1] < 0.0f || weights[1] > 0.0f )
        {
            leftMorphStride = gridSize;
            leftMorphWeight = weights[1];
            leftMorphHeight = &hal_HeightmapBuf_72B570[gridSize];
            leftMorphColor = &hal_MeshColorBuf_72B564[gridSize];
            leftMorphRow = 1;
            leftMorphInverse = 1.0f - leftMorphWeight;
            if ( gridSize > 1u )
            {
                do
                {
                    leftMorphRow += 2;
                    /* -X edge, same LOD. */
                    *leftMorphHeight = (leftMorphHeight[-leftMorphStride] + leftMorphHeight[leftMorphStride]) * 0.5f * leftMorphWeight + leftMorphInverse * *leftMorphHeight;
                    leftMorphHeight += 2 * hal_MeshGridSize_72B574;
                    leftMorphColor->r = (leftMorphColor[-hal_MeshGridSize_72B574].r + leftMorphColor[hal_MeshGridSize_72B574].r) * leftMorphWeight * 0.5f + leftMorphInverse * leftMorphColor->r;
                    leftMorphColor->g = (leftMorphColor[-hal_MeshGridSize_72B574].g + leftMorphColor[hal_MeshGridSize_72B574].g) * leftMorphWeight * 0.5f + leftMorphInverse * leftMorphColor->g;
                    leftMorphColor->b = (leftMorphColor[-hal_MeshGridSize_72B574].b + leftMorphColor[hal_MeshGridSize_72B574].b) * leftMorphWeight * 0.5f + leftMorphInverse * leftMorphColor->b;
                    leftMorphColor->a = (leftMorphColor[-hal_MeshGridSize_72B574].a + leftMorphColor[hal_MeshGridSize_72B574].a) * leftMorphWeight * 0.5f + leftMorphInverse * leftMorphColor->a;
                    leftMorphColor += 2 * hal_MeshGridSize_72B574;
                }
                while ( (uint16_t)leftMorphRow < hal_MeshGridSize_72B574 );
            }
        }
    }
    else
    {
        leftMidStride = gridSize;
        leftMidHeight = &hal_HeightmapBuf_72B570[gridSize];
        leftMidColor = &hal_MeshColorBuf_72B564[gridSize];
        leftMidRow = 1;
        if ( gridSize > 1u )
        {
            do
            {
                leftMidRow += 2;
                /* -X edge, coarser neighbour: same pass along column 0, row stride N. */
                *leftMidHeight = (leftMidHeight[-leftMidStride] + leftMidHeight[leftMidStride]) * 0.5f;
                leftMidHeight += 2 * hal_MeshGridSize_72B574;
                leftMidColor->r = (leftMidColor[-hal_MeshGridSize_72B574].r + leftMidColor[hal_MeshGridSize_72B574].r) * 0.5f;
                leftMidColor->g = (leftMidColor[-hal_MeshGridSize_72B574].g + leftMidColor[hal_MeshGridSize_72B574].g) * 0.5f;
                leftMidColor->b = (leftMidColor[-hal_MeshGridSize_72B574].b + leftMidColor[hal_MeshGridSize_72B574].b) * 0.5f;
                leftMidColor->a = (leftMidColor[-hal_MeshGridSize_72B574].a + leftMidColor[hal_MeshGridSize_72B574].a) * 0.5f;
                leftMidColor += 2 * hal_MeshGridSize_72B574;
            }
            while ( (uint16_t)leftMidRow < hal_MeshGridSize_72B574 );
        }
        if ( weights[1] < 0.0f || weights[1] > 0.0f )
        {
            leftQuadWeight = weights[1];
            leftQuadInverse = 1.0f - leftQuadWeight;
            leftQuadRow = 1;
            if ( gridSize > 1u )
            {
                leftRows3 = (uint16_t)(3 * gridSize);
                leftRows3Floats = leftRows3;
                leftRows2 = (uint16_t)(2 * gridSize);
                leftRows2Floats = leftRows2;
                do
                {
                    leftQuadIndex = gridSize * (uint16_t)leftQuadRow;
                    leftQuadHeight = &hal_HeightmapBuf_72B570[leftQuadIndex];
                    leftQuadColor = &hal_MeshColorBuf_72B564[leftQuadIndex];
                    /* -X edge quarter blend: rows r, r+1, r+2 between r-1 and r+3. */
                    *leftQuadHeight = (leftQuadHeight[-gridSize] * 0.75f + leftQuadHeight[leftRows3] * 0.25f) * leftQuadWeight + leftQuadInverse * *leftQuadHeight;
                    leftQuadColor->r = (leftQuadColor[-hal_MeshGridSize_72B574].r * 0.75f + leftQuadColor[leftRows3Floats].r * 0.25f) * leftQuadWeight + leftQuadInverse * leftQuadColor->r;
                    leftQuadColor->g = (leftQuadColor[-hal_MeshGridSize_72B574].g * 0.75f + leftQuadColor[leftRows3Floats].g * 0.25f) * leftQuadWeight + leftQuadInverse * leftQuadColor->g;
                    leftQuadColor->b = (leftQuadColor[-hal_MeshGridSize_72B574].b * 0.75f + leftQuadColor[leftRows3Floats].b * 0.25f) * leftQuadWeight + leftQuadInverse * leftQuadColor->b;
                    leftQuadColor->a = (leftQuadColor[-hal_MeshGridSize_72B574].a * 0.75f + leftQuadColor[leftRows3Floats].a * 0.25f) * leftQuadWeight + leftQuadInverse * leftQuadColor->a;
                    leftQuadHeight[hal_MeshGridSize_72B574] = (leftQuadHeight[-hal_MeshGridSize_72B574] + leftQuadHeight[leftRows3]) * 0.5f * leftQuadWeight + leftQuadInverse * leftQuadHeight[hal_MeshGridSize_72B574];
                    leftQuadColor[hal_MeshGridSize_72B574].r = (leftQuadColor[-hal_MeshGridSize_72B574].r + leftQuadColor[leftRows3Floats].r) * leftQuadWeight * 0.5f + leftQuadInverse * leftQuadColor[hal_MeshGridSize_72B574].r;
                    leftQuadColor[hal_MeshGridSize_72B574].g = (leftQuadColor[-hal_MeshGridSize_72B574].g + leftQuadColor[leftRows3Floats].g) * leftQuadWeight * 0.5f + leftQuadInverse * leftQuadColor[hal_MeshGridSize_72B574].g;
                    leftQuadColor[hal_MeshGridSize_72B574].b = (leftQuadColor[-hal_MeshGridSize_72B574].b + leftQuadColor[leftRows3Floats].b) * leftQuadWeight * 0.5f + leftQuadInverse * leftQuadColor[hal_MeshGridSize_72B574].b;
                    leftQuadColor[hal_MeshGridSize_72B574].a = (leftQuadColor[-hal_MeshGridSize_72B574].a + leftQuadColor[leftRows3Floats].a) * leftQuadWeight * 0.5f + leftQuadInverse * leftQuadColor[hal_MeshGridSize_72B574].a;
                    leftQuadHeight[leftRows2] = (leftQuadHeight[-hal_MeshGridSize_72B574] * 0.25f + leftQuadHeight[leftRows3] * 0.75f) * leftQuadWeight + leftQuadInverse * leftQuadHeight[leftRows2];
                    leftQuadColor[leftRows2Floats].r = (leftQuadColor[-hal_MeshGridSize_72B574].r * 0.25f + leftQuadColor[leftRows3Floats].r * 0.75f) * leftQuadWeight + leftQuadInverse * leftQuadColor[leftRows2Floats].r;
                    leftQuadColor[leftRows2Floats].g = (leftQuadColor[-hal_MeshGridSize_72B574].g * 0.25f + leftQuadColor[leftRows3Floats].g * 0.75f) * leftQuadWeight + leftQuadInverse * leftQuadColor[leftRows2Floats].g;
                    leftQuadColor[leftRows2Floats].b = (leftQuadColor[-hal_MeshGridSize_72B574].b * 0.25f + leftQuadColor[leftRows3Floats].b * 0.75f) * leftQuadWeight + leftQuadInverse * leftQuadColor[leftRows2Floats].b;
                    leftQuadColor[leftRows2Floats].a = (leftQuadColor[-hal_MeshGridSize_72B574].a * 0.25f + leftQuadColor[leftRows3Floats].a * 0.75f) * leftQuadWeight + leftQuadInverse * leftQuadColor[leftRows2Floats].a;
                    leftQuadRow += 4;
                }
                while ( (uint16_t)leftQuadRow < hal_MeshGridSize_72B574 );
                weights = blendWeights;
            }
        }
    }
    if ( *edgeLOD == edgeLOD[2] )
    {
        if ( weights[2] < 0.0f || weights[2] > 0.0f )
        {
            rightMorphStride = gridSize;
            rightMorphWeight = weights[2];
            rightMorphIndex = 2 * gridSize - 1;
            rightMorphHeight = &hal_HeightmapBuf_72B570[rightMorphIndex];
            rightMorphInverse = 1.0f - rightMorphWeight;
            rightMorphColor = &hal_MeshColorBuf_72B564[rightMorphIndex];
            rightMorphRow = 1;
            if ( gridSize > 1u )
            {
                do
                {
                    rightMorphRow += 2;
                    /* +X edge, same LOD. */
                    *rightMorphHeight = (rightMorphHeight[-rightMorphStride] + rightMorphHeight[rightMorphStride]) * 0.5f * rightMorphWeight + rightMorphInverse * *rightMorphHeight;
                    rightMorphHeight += 2 * hal_MeshGridSize_72B574;
                    rightMorphColor->r = (rightMorphColor[-hal_MeshGridSize_72B574].r + rightMorphColor[hal_MeshGridSize_72B574].r) * rightMorphWeight * 0.5f + rightMorphInverse * rightMorphColor->r;
                    rightMorphColor->g = (rightMorphColor[-hal_MeshGridSize_72B574].g + rightMorphColor[hal_MeshGridSize_72B574].g) * rightMorphWeight * 0.5f + rightMorphInverse * rightMorphColor->g;
                    rightMorphColor->b = (rightMorphColor[-hal_MeshGridSize_72B574].b + rightMorphColor[hal_MeshGridSize_72B574].b) * rightMorphWeight * 0.5f + rightMorphInverse * rightMorphColor->b;
                    rightMorphColor->a = (rightMorphColor[-hal_MeshGridSize_72B574].a + rightMorphColor[hal_MeshGridSize_72B574].a) * rightMorphWeight * 0.5f + rightMorphInverse * rightMorphColor->a;
                    rightMorphColor += 2 * hal_MeshGridSize_72B574;
                }
                while ( (uint16_t)rightMorphRow < hal_MeshGridSize_72B574 );
            }
        }
    }
    else
    {
        rightMidStride = gridSize;
        rightColumn = gridSize - 1;
        rightMidIndex = (uint16_t)rightMidStride + (uint16_t)rightMidStride - 1;
        rightMidHeight = &hal_HeightmapBuf_72B570[rightMidIndex];
        rightMidColor = &hal_MeshColorBuf_72B564[rightMidIndex];
        rightMidRow = 1;
        if ( gridSize > 1u )
        {
            do
            {
                rightMidRow += 2;
                /* +X edge, coarser neighbour: last column. */
                *rightMidHeight = (rightMidHeight[-rightMidStride] + rightMidHeight[rightMidStride]) * 0.5f;
                rightMidHeight += 2 * hal_MeshGridSize_72B574;
                rightMidColor->r = (rightMidColor[-hal_MeshGridSize_72B574].r + rightMidColor[hal_MeshGridSize_72B574].r) * 0.5f;
                rightMidColor->g = (rightMidColor[-hal_MeshGridSize_72B574].g + rightMidColor[hal_MeshGridSize_72B574].g) * 0.5f;
                rightMidColor->b = (rightMidColor[-hal_MeshGridSize_72B574].b + rightMidColor[hal_MeshGridSize_72B574].b) * 0.5f;
                rightMidColor->a = (rightMidColor[-hal_MeshGridSize_72B574].a + rightMidColor[hal_MeshGridSize_72B574].a) * 0.5f;
                rightMidColor += 2 * hal_MeshGridSize_72B574;
            }
            while ( (uint16_t)rightMidRow < hal_MeshGridSize_72B574 );
        }
        if ( weights[2] < 0.0f || weights[2] > 0.0f )
        {
            rightQuadWeight = weights[2];
            rightQuadInverse = 1.0f - rightQuadWeight;
            rightQuadRow = 1;
            if ( gridSize > 1u )
            {
                rightRows3 = (uint16_t)(3 * gridSize);
                rightRows3Floats = rightRows3;
                rightRows2 = (uint16_t)(2 * gridSize);
                rightRows2Floats = rightRows2;
                do
                {
                    rightQuadIndex = rightColumn + gridSize * (uint16_t)rightQuadRow;
                    rightQuadHeight = &hal_HeightmapBuf_72B570[rightQuadIndex];
                    rightQuadColor = &hal_MeshColorBuf_72B564[rightQuadIndex];
                    /* +X edge quarter blend. */
                    *rightQuadHeight = (rightQuadHeight[-gridSize] * 0.75f + rightQuadHeight[rightRows3] * 0.25f) * rightQuadWeight + rightQuadInverse * *rightQuadHeight;
                    rightQuadColor->r = (rightQuadColor[-hal_MeshGridSize_72B574].r * 0.75f + rightQuadColor[rightRows3Floats].r * 0.25f) * rightQuadWeight + rightQuadInverse * rightQuadColor->r;
                    rightQuadColor->g = (rightQuadColor[-hal_MeshGridSize_72B574].g * 0.75f + rightQuadColor[rightRows3Floats].g * 0.25f) * rightQuadWeight + rightQuadInverse * rightQuadColor->g;
                    rightQuadColor->b = (rightQuadColor[-hal_MeshGridSize_72B574].b * 0.75f + rightQuadColor[rightRows3Floats].b * 0.25f) * rightQuadWeight + rightQuadInverse * rightQuadColor->b;
                    rightQuadColor->a = (rightQuadColor[-hal_MeshGridSize_72B574].a * 0.75f + rightQuadColor[rightRows3Floats].a * 0.25f) * rightQuadWeight + rightQuadInverse * rightQuadColor->a;
                    rightQuadHeight[hal_MeshGridSize_72B574] = (rightQuadHeight[-hal_MeshGridSize_72B574] + rightQuadHeight[rightRows3]) * 0.5f * rightQuadWeight + rightQuadInverse * rightQuadHeight[hal_MeshGridSize_72B574];
                    rightQuadColor[hal_MeshGridSize_72B574].r = (rightQuadColor[-hal_MeshGridSize_72B574].r + rightQuadColor[rightRows3Floats].r) * rightQuadWeight * 0.5f + rightQuadInverse * rightQuadColor[hal_MeshGridSize_72B574].r;
                    rightQuadColor[hal_MeshGridSize_72B574].g = (rightQuadColor[-hal_MeshGridSize_72B574].g + rightQuadColor[rightRows3Floats].g) * rightQuadWeight * 0.5f + rightQuadInverse * rightQuadColor[hal_MeshGridSize_72B574].g;
                    rightQuadColor[hal_MeshGridSize_72B574].b = (rightQuadColor[-hal_MeshGridSize_72B574].b + rightQuadColor[rightRows3Floats].b) * rightQuadWeight * 0.5f + rightQuadInverse * rightQuadColor[hal_MeshGridSize_72B574].b;
                    rightQuadColor[hal_MeshGridSize_72B574].a = (rightQuadColor[-hal_MeshGridSize_72B574].a + rightQuadColor[rightRows3Floats].a) * rightQuadWeight * 0.5f + rightQuadInverse * rightQuadColor[hal_MeshGridSize_72B574].a;
                    rightQuadHeight[rightRows2] = (rightQuadHeight[-hal_MeshGridSize_72B574] * 0.25f + rightQuadHeight[rightRows3] * 0.75f) * rightQuadWeight + rightQuadInverse * rightQuadHeight[rightRows2];
                    rightQuadColor[rightRows2Floats].r = (rightQuadColor[-hal_MeshGridSize_72B574].r * 0.25f + rightQuadColor[rightRows3Floats].r * 0.75f) * rightQuadWeight + rightQuadInverse * rightQuadColor[rightRows2Floats].r;
                    rightQuadColor[rightRows2Floats].g = (rightQuadColor[-hal_MeshGridSize_72B574].g * 0.25f + rightQuadColor[rightRows3Floats].g * 0.75f) * rightQuadWeight + rightQuadInverse * rightQuadColor[rightRows2Floats].g;
                    rightQuadColor[rightRows2Floats].b = (rightQuadColor[-hal_MeshGridSize_72B574].b * 0.25f + rightQuadColor[rightRows3Floats].b * 0.75f) * rightQuadWeight + rightQuadInverse * rightQuadColor[rightRows2Floats].b;
                    rightQuadColor[rightRows2Floats].a = (rightQuadColor[-hal_MeshGridSize_72B574].a * 0.25f + rightQuadColor[rightRows3Floats].a * 0.75f) * rightQuadWeight + rightQuadInverse * rightQuadColor[rightRows2Floats].a;
                    rightQuadRow += 4;
                }
                while ( (uint16_t)rightQuadRow < hal_MeshGridSize_72B574 );
                weights = blendWeights;
            }
        }
    }
    if ( (*weights < 0.0f || *weights > 0.0f) && gridSize > 2u )
    {
        innerWeight = *weights;
        innerStride = gridSize;
        innerRow = 1;
        lastCol = gridSize - 1;
        innerRowSaved = 1;
        innerInverse = 1.0f - *weights;
        if ( lastCol > 1 )
        {
            innerRowU16 = 1;
            do
            {
                innerIndex = innerRowU16 * innerStride + 1;
                innerHeight = &hal_HeightmapBuf_72B570[innerIndex];
                innerColor = &hal_MeshColorBuf_72B564[innerIndex];
                innerCol = 1;
                if ( lastCol > 1 )
                {
                    rowIsOdd = innerRow & 1;
                    colLowByte = 1;
                    for ( rowIsOddSaved = rowIsOdd; ; rowIsOdd = rowIsOddSaved )
                    {
                        neighbourOffset = colLowByte & 1;
                        if ( rowIsOdd )
                            neighbourOffset += innerStride;
                        if ( neighbourOffset )
                        {
                            /* Interior morph: offset 1 (even row), N (odd row, even col), N+1 (odd/odd = cell diagonal). Even/even cells stay. */
                            *innerHeight = (innerHeight[-neighbourOffset] + innerHeight[neighbourOffset]) * 0.5f * innerWeight + innerInverse * *innerHeight;
                            innerColor->r = (innerColor[neighbourOffset].r + innerColor[-neighbourOffset].r) * innerWeight * 0.5f + innerInverse * innerColor->r;
                            innerColor->g = (innerColor[neighbourOffset].g + innerColor[-neighbourOffset].g) * innerWeight * 0.5f + innerInverse * innerColor->g;
                            innerColor->b = (innerColor[neighbourOffset].b + innerColor[-neighbourOffset].b) * innerWeight * 0.5f + innerInverse * innerColor->b;
                            innerColor->a = (innerColor[neighbourOffset].a + innerColor[-neighbourOffset].a) * innerWeight * 0.5f + innerInverse * innerColor->a;
                        }
                        ++innerHeight;
                        ++innerColor;
                        ++innerCol;
                        innerStride = gridSize;
                        colLowByte = (char)innerCol;
                        if ( (uint16_t)innerCol >= gridSize - 1 )
                            break;
                    }
                    innerRow = innerRowSaved;
                }
                ++innerRow;
                innerStride = gridSize;
                innerRowU16 = (uint16_t)innerRow;
                innerRowSaved = innerRow;
                lastCol = gridSize - 1;
            }
            while ( (uint16_t)innerRow < lastCol );
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_GenerateMeshVerts_5837D0                                       */
/* ------------------------------------------------------------------ */

int __cdecl hal_GenerateMeshVerts_5837D0(int16_t meshStep,
                                         float   startX,
                                         float   baseY,
                                         float   startZ) {
    double                   stepCopy;
    double                   baseYCopy;
    double                   curZ;
    float                   *heightPtr;
    struct hal_vertex_float *outVtx;
    int                      rowsLeft;
    int                      gridMinus1;
    double                   curX;
    int                      colsLeft;
    double                   elevation;
    double                   lastElevation;
    float                    step;

    step = (float)((double)((uint32_t)(int32_t)meshStep << (hal_HeightmapLOD_72B568 & 31))
                 * 0.00390625f);
    stepCopy  = (double)step;
    baseYCopy = (double)baseY;
    curZ      = (double)startZ;
    heightPtr = hal_HeightmapBuf_72B570;
    outVtx    = hal_MeshVertexBuf_72B56C;
    rowsLeft  = hal_MeshGridSize_72B574;
    gridMinus1 = hal_MeshGridSize_72B574 - 1;
    do {
        curX     = (double)startX;
        colsLeft = gridMinus1;
        do {
            outVtx->x = (float)curX;
            outVtx->z = (float)curZ;
            elevation = baseYCopy + (double)*heightPtr;
            ++outVtx;
            ++heightPtr;
            outVtx[-1].y = (float)elevation;
            curX = curX + stepCopy;
            --colsLeft;
        } while (colsLeft);
        outVtx->x = (float)curX;
        outVtx->z = (float)curZ;
        curZ     = curZ + stepCopy;
        lastElevation = baseYCopy + (double)*heightPtr;
        ++outVtx;
        ++heightPtr;
        outVtx[-1].y = (float)lastElevation;
        --rowsLeft;
    } while (rowsLeft);
    return (int)hal_MeshGridSize_72B574 * (int)hal_MeshGridSize_72B574;
}

/* ------------------------------------------------------------------ */
/*  hal_AllocHeightmapBuffers_583880                                   */
/* ------------------------------------------------------------------ */

char hal_AllocHeightmapBuffers_583880(void)
{
    hal_HeightmapBuf_72B570 = (float *)gsys_Malloc_5846F0(0x144u, 128);
    if ( hal_HeightmapBuf_72B570 )
    {
        hal_MeshColorBuf_72B564 =
            (struct hal_mesh_color *)gsys_Malloc_5846F0(0x510u, 128);
        if ( hal_MeshColorBuf_72B564 )
        {
            hal_MeshVertexBuf_72B56C =
                (struct hal_vertex_float *)gsys_Malloc_5846F0(0x3CCu, 128);
            if ( hal_MeshVertexBuf_72B56C )
                return 1;
            gsys_free_584960(hal_MeshColorBuf_72B564);
        }
        gsys_free_584960(hal_HeightmapBuf_72B570);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  hal_FreeHeightmapBuffers_5838F0                                    */
/* ------------------------------------------------------------------ */

void hal_FreeHeightmapBuffers_5838F0(void)
{
    gsys_free_584960(hal_MeshVertexBuf_72B56C);
    gsys_free_584960(hal_MeshColorBuf_72B564);
    gsys_free_584960(hal_HeightmapBuf_72B570);
}
