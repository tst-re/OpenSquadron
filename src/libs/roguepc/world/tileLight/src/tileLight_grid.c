/**
 * @file tileLight_grid.c
 * @brief Binding of lights to heightmap cells through the world map-node
 *        pool: static heightmap lights (LightCoverage2x2) and dynamic lights
 *        (BinLightToGrid).
 *
 * Both walk the clamped cell box around the light and link one map node per
 * covered cell into world_hmap_703FA0.omap[cell]: kind 2 nodes
 * (world_HMapLightEntry) for static lights, kind 1 nodes
 * (tileLight_LightVars) for dynamic lights. The nodes come from the map-node
 * free list headed by world_CurrentMapNode_703DCC.
 *
 * The original's compares are fcomp + fnstsw + test ah,1 / test ah,41h,
 * which send a NaN into the "less than" branch; the C conditions are
 * written as negations (!(a >= b)) so a NaN takes the same branch.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/tileLight_internal.h"

//----- (004D2BA7) --------------------------------------------------------
int __cdecl tileLight_LightCoverage2x2_4D2BA7(struct world_HMapLightEntry *coverageEntry, int commitPass)
{
    double dzFull;
    double dxFull;
    double dyAbove;
    double dyBelow;
    float dy;
    float dx;
    struct world_HMapCell *cell;
    int coveredCount;
    float heightScale;
    int rowZ;
    int freeNext;
    int freePrev;
    int chainHead;
    int walkIdx;
    int cellIndex;
    float distSq;
    int colX;
    int rowZMax;
    int nodeIdx;
    int colXMax;
    float radiusSq;
    float dz;

    coveredCount = 0;
    /* World -> grid units in place; the count pass restores them at the end. */
    coverageEntry->vec.x = coverageEntry->vec.x / 2.0f;
    coverageEntry->vec.y = coverageEntry->vec.y / 2.0f;
    coverageEntry->vec.z = coverageEntry->vec.z / 2.0f;
    coverageEntry->radius = coverageEntry->radius / 2.0f;
    radiusSq = coverageEntry->radius * coverageEntry->radius;
    heightScale = world_hmap_703FA0.vScale / 256.0f / 2.0f;
    rowZ = (int)(coverageEntry->vec.z - coverageEntry->radius);
    if ( rowZ < 0 )
        rowZ = 0;
    rowZMax = (int)(coverageEntry->vec.z + coverageEntry->radius);
    if ( rowZMax >= world_hmap_703FA0.gridHeight )
        rowZMax = world_hmap_703FA0.gridHeight - 1;
    colXMax = (int)(coverageEntry->vec.x + coverageEntry->radius);
    if ( colXMax >= world_hmap_703FA0.gridWidth )
        colXMax = world_hmap_703FA0.gridWidth - 1;
next_row:
    if ( rowZ <= rowZMax )
    {
        /* Column range start, recomputed per row. */
        colX = (int)(coverageEntry->vec.x - coverageEntry->radius);
        if ( colX < 0 )
            colX = 0;
        cellIndex = world_hmap_703FA0.gridWidth * rowZ + colX;
        while ( 1 )
        {
            if ( colX > colXMax )
            {
                ++rowZ;
                goto next_row;
            }
            cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK];
            /* dz / dx minus 1 when > 0 (BinLightToGrid uses 0.5). */
            dzFull = coverageEntry->vec.z - (double)rowZ;
            dz = (float)dzFull;
            if ( dzFull > 0.0 )
                dz = dz - 1.0f;
            dxFull = coverageEntry->vec.x - (double)colX;
            dx = (float)dxFull;
            if ( dxFull > 0.0 )
                dx = dx - 1.0f;
            dyAbove = (double)cell->maxHeight * heightScale - coverageEntry->vec.y;
            dy = (float)dyAbove;
            if ( !(dyAbove >= 0.0) )
            {
                dyBelow = coverageEntry->vec.y - (double)cell->minHeight * heightScale;
                dy = (float)dyBelow;
                if ( !(dyBelow >= 0.0) )
                    dy = 0.0f;
            }
            if ( coverageEntry->coverageFlag
              || (distSq = dx * dx + dy * dy + dz * dz, !(distSq >= radiusSq)) )
            {
                ++coveredCount;
                /* The count pass skips ++cellIndex below (unused there). */
                if ( !commitPass )
                    goto next_col;
                nodeIdx = world_CurrentMapNode_703DCC;
                if ( world_CurrentMapNode_703DCC == 0xFFFF )
                    return coveredCount;
                /* Full unlink of the free-list head. */
                freeNext = world_MapNode_703F8C[world_CurrentMapNode_703DCC].nextIndex;
                if ( freeNext != 0xFFFF )
                    world_MapNode_703F8C[freeNext].prevIndex = world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex;
                freePrev = world_MapNode_703F8C[nodeIdx].prevIndex;
                if ( freePrev == 0xFFFF )
                    world_CurrentMapNode_703DCC = world_MapNode_703F8C[nodeIdx].nextIndex;
                else
                    world_MapNode_703F8C[freePrev].nextIndex = world_MapNode_703F8C[nodeIdx].nextIndex;
                chainHead = world_hmap_703FA0.omap[cellIndex];
                if ( chainHead == 0xFFFF )
                {
                    world_MapNode_703F8C[nodeIdx].prevIndex = 0xFFFF;
                    world_MapNode_703F8C[nodeIdx].nextIndex = 0xFFFF;
                    world_hmap_703FA0.omap[cellIndex] = (uint16_t)nodeIdx;
                }
                else
                {
                    /* Insert before the first kind-2 node, else append. */
                    for ( walkIdx = chainHead & 0x7FFF;
                          world_MapNode_703F8C[walkIdx].kind != 2;
                          walkIdx = world_MapNode_703F8C[walkIdx].nextIndex )
                    {
                        if ( world_MapNode_703F8C[walkIdx].nextIndex == 0xFFFF )
                        {
                            world_MapNode_703F8C[walkIdx].nextIndex = (uint16_t)nodeIdx;
                            world_MapNode_703F8C[nodeIdx].prevIndex = (uint16_t)walkIdx;
                            walkIdx = 0xFFFF;
                            world_MapNode_703F8C[nodeIdx].nextIndex = 0xFFFF;
                            break;
                        }
                    }
                    if ( walkIdx != 0xFFFF )
                    {
                        world_MapNode_703F8C[nodeIdx].prevIndex = world_MapNode_703F8C[walkIdx].prevIndex;
                        /* A head insert drops omap bit 15. */
                        if ( world_MapNode_703F8C[nodeIdx].prevIndex == 0xFFFF )
                            world_hmap_703FA0.omap[cellIndex] = (uint16_t)nodeIdx;
                        else
                            world_MapNode_703F8C[world_MapNode_703F8C[walkIdx].prevIndex].nextIndex = (uint16_t)nodeIdx;
                        world_MapNode_703F8C[nodeIdx].nextIndex = (uint16_t)walkIdx;
                        world_MapNode_703F8C[walkIdx].prevIndex = (uint16_t)nodeIdx;
                    }
                }
                /* Map node kind 2 = world_HMapLightEntry. */
                world_MapNode_703F8C[nodeIdx].kind = 2;
                world_MapNode_703F8C[nodeIdx].cellIndex = (uint16_t)cellIndex;
                world_MapNode_703F8C[nodeIdx].value = coverageEntry;
            }
            ++cellIndex;
next_col:
            ++colX;
        }
    }
    if ( !commitPass )
    {
        /* Count pass: undo the halving. */
        coverageEntry->vec.x = coverageEntry->vec.x * 2.0f;
        coverageEntry->vec.y = coverageEntry->vec.y * 2.0f;
        coverageEntry->vec.z = coverageEntry->vec.z * 2.0f;
        coverageEntry->radius = coverageEntry->radius * 2.0f;
    }
    return coveredCount;
}

//----- (004D4774) --------------------------------------------------------
void __cdecl tileLight_BinLightToGrid_4D4774(struct tileLight_LightVars *light, uint16_t *outNodeIdxArr)
{
    double dzFull;
    double dxFull;
    double distSqXZFull;
    double dyAbove;
    double dyBelow;
    float x;
    float posXRel;
    int nodeBudget;
    float dx;
    float dy;
    float heightScale;
    int rowZ;
    int chainHead;
    int walkIdx;
    int cellIndex;
    struct map_node *node;
    float distSqXZ;
    int col;
    uint16_t *wordPtr;
    uint16_t *omapPtr;
    int rowZMax;
    int colXMax;
    int colSpan;
    int colXMin;
    int rowSkip;
    float radius;
    float radiusSq;
    float z;
    float y;
    float dz;
    float dzSq;

    x = light->light.vec.x;
    y = light->light.vec.y;
    z = light->light.vec.z;
    radius = light->light.radius;
    /* Cell heights are int8 in vScale / 256 world units; / 2 -> grid units. */
    heightScale = world_hmap_703FA0.vScale / 256.0f / 2.0f;
    rowZ = (int)(z - radius);
    if ( rowZ < 0 )
        rowZ = 0;
    rowZMax = (int)(z + radius);
    if ( rowZMax >= world_hmap_703FA0.gridHeight )
        rowZMax = world_hmap_703FA0.gridHeight - 1;
    colXMax = (int)(x + radius);
    if ( colXMax >= world_hmap_703FA0.gridWidth )
        colXMax = world_hmap_703FA0.gridWidth - 1;
    colXMin = (int)(x - radius);
    if ( colXMin < 0 )
        colXMin = 0;
    cellIndex = world_hmap_703FA0.gridWidth * rowZ + colXMin;
    wordPtr = &world_hmap_703FA0.words[cellIndex];
    omapPtr = &world_hmap_703FA0.omap[cellIndex];
    colSpan = colXMax - colXMin;
    posXRel = (float)(x - (double)colXMin);
    /* Pointer advance from the column after colXMax to colXMin of the next row. */
    rowSkip = world_hmap_703FA0.gridWidth - colSpan - 1;
    radiusSq = radius * radius;
    nodeBudget = 64;
next_row:
    if ( rowZ > rowZMax )
    {
        *outNodeIdxArr = 0xFFFF;
        if ( world_CurrentMapNode_703DCC != 0xFFFF )
            world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = 0xFFFF;
    }
    else
    {
        /* Distance to a grid line of the row: z - rowZ, minus 1 when > 0.5. */
        dzFull = z - (double)rowZ;
        dz = (float)dzFull;
        if ( dzFull > 0.5 )
            dz = dz - 1.0f;
        dzSq = dz * dz;
        for ( col = 0; ; ++col )
        {
            if ( col > colSpan )
            {
                wordPtr += rowSkip;
                omapPtr += rowSkip;
                cellIndex += rowSkip;
                ++rowZ;
                goto next_row;
            }
            dxFull = posXRel - (double)col;
            dx = (float)dxFull;
            if ( dxFull > 0.5 )
                dx = dx - 1.0f;
            /* The XZ sum is stored to float but compared unrounded. */
            distSqXZFull = (double)dx * dx + dzSq;
            distSqXZ = (float)distSqXZFull;
            if ( !(distSqXZFull >= radiusSq) )
            {
                dyAbove = (double)world_hmap_703FA0.cells[*wordPtr & WORLD_HMAPWORD_CELL_INDEX_MASK].maxHeight * heightScale - y;
                dy = (float)dyAbove;
                if ( !(dyAbove >= 0.0) )
                {
                    dyBelow = y - (double)world_hmap_703FA0.cells[*wordPtr & WORLD_HMAPWORD_CELL_INDEX_MASK].minHeight * heightScale;
                    dy = (float)dyBelow;
                    if ( !(dyBelow >= 0.0) )
                        dy = 0.0f;
                }
                if ( !((double)dy * dy + distSqXZ >= radiusSq) )
                {
                    if ( world_CurrentMapNode_703DCC == 0xFFFF )
                    {
                        /* Map-node pool exhausted: terminate the list and stop. */
                        *outNodeIdxArr = 0xFFFF;
                        return;
                    }
                    /* Pop the free-list head; the new head's prevIndex is reset
                     * once, after the scan. */
                    node = &world_MapNode_703F8C[world_CurrentMapNode_703DCC];
                    *outNodeIdxArr++ = world_CurrentMapNode_703DCC;
                    chainHead = *omapPtr;
                    if ( chainHead == 0xFFFF )
                    {
                        /* Empty cell: the light node becomes the chain head. */
                        *omapPtr = world_CurrentMapNode_703DCC;
                        world_CurrentMapNode_703DCC = node->nextIndex;
                        node->prevIndex = 0xFFFF;
                        node->nextIndex = 0xFFFF;
                    }
                    else
                    {
                        /* Insert before the first non-tile node (kind != 0), else append. */
                        for ( walkIdx = chainHead & 0x7FFF;
                              !world_MapNode_703F8C[walkIdx].kind;
                              walkIdx = world_MapNode_703F8C[walkIdx].nextIndex )
                        {
                            if ( world_MapNode_703F8C[walkIdx].nextIndex == 0xFFFF )
                            {
                                world_MapNode_703F8C[walkIdx].nextIndex = world_CurrentMapNode_703DCC;
                                world_CurrentMapNode_703DCC = node->nextIndex;
                                node->prevIndex = (uint16_t)walkIdx;
                                walkIdx = 0xFFFF;
                                node->nextIndex = 0xFFFF;
                                break;
                            }
                        }
                        if ( walkIdx != 0xFFFF )
                        {
                            node->prevIndex = world_MapNode_703F8C[walkIdx].prevIndex;
                            /* A head insert drops omap bit 15. */
                            if ( node->prevIndex == 0xFFFF )
                                *omapPtr = world_CurrentMapNode_703DCC;
                            else
                                world_MapNode_703F8C[world_MapNode_703F8C[walkIdx].prevIndex].nextIndex = world_CurrentMapNode_703DCC;
                            world_MapNode_703F8C[walkIdx].prevIndex = world_CurrentMapNode_703DCC;
                            world_CurrentMapNode_703DCC = node->nextIndex;
                            node->nextIndex = (uint16_t)walkIdx;
                        }
                    }
                    /* Map node kind 1 = tileLight_LightVars. */
                    node->kind = 1;
                    node->cellIndex = (uint16_t)cellIndex;
                    node->value = light;
                    /* At most 64 nodes; with all 64 used no terminator is written
                     * (readers stop at 64). */
                    if ( !--nodeBudget )
                        break;
                }
            }
            ++wordPtr;
            ++omapPtr;
            ++cellIndex;
        }
        if ( world_CurrentMapNode_703DCC != 0xFFFF )
            world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = 0xFFFF;
    }
}
