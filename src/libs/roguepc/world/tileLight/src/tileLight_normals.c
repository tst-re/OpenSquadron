/**
 * @file tileLight_normals.c
 * @brief Per-tile vertex normals at the three lighting LOD levels, and the
 *        CNorm pool harvester.
 *
 * A tile's 5x5 vertex normals are built in three steps, each one a lighting
 * LOD level recorded in flags & 3 (3 = none, 2 = corners, 1 = + midpoints,
 * 0 = all 25): tileLight_CalcCornerNormals_4D0920 (4 corners),
 * tileLight_CalcMidNormals_4D0EBA (5 midpoints of the 3x3 grid) and
 * tileLight_CalcFullNormals_4D139E (the remaining 16). The normals live in
 * 5-vector blocks of tileLight_CNormPool_704024 referenced by
 * tileCache_Tile::cnormSlots[]; blocks come from the CNorm free stack, which
 * tileLight_HarvestUnusedCNorm_4D0D89 refills from tiles in the LRU chain.
 *
 * Each normal is (h[x-1] - h[x+1], 256 / vScale, h[z-1] - h[z+1]) divided by
 * its length, with the int8 stencil heights of world_HMapCell (row * 5 +
 * col). Samples outside the cell come from the x-1 / x+1 / z-1 / z+1
 * neighbour cell (the tile's own cell at the map border). The builders read
 * words, cells, vScale, gridWidth and gridHeight off their descriptor
 * parameter, which is the terrain heightmap or worldWater's 4x4 water
 * descriptor.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/tileLight_internal.h"

//----- (004D0920) --------------------------------------------------------
void __cdecl tileLight_CalcCornerNormals_4D0920(struct tileCache_Tile *tile, struct world_hmap *hmap)
{
    int8_t *stencilNextZ;
    int8_t *stencilPrevZ;
    int8_t *stencilNextX;
    int8_t *stencilPrevX;
    int8_t *stencil;
    float nx0, nx1, nx2, nx3;
    struct math_vec3 *normals;
    float len0, len1, len2, len3;
    int cellIndex;
    float nz0, nz1, nz2, nz3;
    float ny;

    cellIndex = hmap->gridWidth * tile->tileZ + tile->tileX;
    stencil = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    /* Y of the unnormalised normal; +Y points into the ground (Y-down world). */
    ny = 256.0f / hmap->vScale;
    /* Lazily take a 5-vector block into slot 0; on exhaustion harvest, and if
     * that fails return with the LOD state unchanged. */
    if ( !tile->cnormSlots[0] )
    {
        if ( !tileLight_CNormFreeTop_70402C && !tileLight_HarvestUnusedCNorm_4D0D89() )
            return;
        tile->cnormSlots[0] = tileLight_CNormFreeStack_70400C[--tileLight_CNormFreeTop_70402C];
    }
    normals = &tileLight_CNormPool_704024[tile->cnormSlots[0]];
    /* Neighbour stencils x-1, x+1, z-1, z+1; the tile's own cell at the map border. */
    if ( tile->tileX <= 0 )
        stencilPrevX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevX = hmap->cells[hmap->words[cellIndex - 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileX >= hmap->gridWidth - 1 )
        stencilNextX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextX = hmap->cells[hmap->words[cellIndex + 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ <= 0 )
        stencilPrevZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevZ = hmap->cells[hmap->words[cellIndex - hmap->gridWidth] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ >= hmap->gridHeight - 1 )
        stencilNextZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextZ = hmap->cells[hmap->words[hmap->gridWidth + cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    /* slot0[0..3] = corners (0,0) (4,0) (0,4) (4,4); slot0[4] is written by CalcFullNormals. */
    nx0 = (float)(stencilPrevX[3] - stencil[1]);
    nz0 = (float)(stencilPrevZ[15] - stencil[5]);
    len0 = (float)sqrt(nx0 * nx0 + ny * ny + nz0 * nz0);
    normals->x = nx0 / len0;
    normals->y = ny / len0;
    normals->z = nz0 / len0;
    nx1 = (float)(stencil[3] - stencilNextX[1]);
    nz1 = (float)(stencilPrevZ[19] - stencil[9]);
    len1 = (float)sqrt(nx1 * nx1 + ny * ny + nz1 * nz1);
    normals[1].x = nx1 / len1;
    normals[1].y = ny / len1;
    normals[1].z = nz1 / len1;
    nx2 = (float)(stencilPrevX[23] - stencil[21]);
    nz2 = (float)(stencil[15] - stencilNextZ[5]);
    len2 = (float)sqrt(nx2 * nx2 + ny * ny + nz2 * nz2);
    normals[2].x = nx2 / len2;
    normals[2].y = ny / len2;
    normals[2].z = nz2 / len2;
    nx3 = (float)(stencil[23] - stencilNextX[21]);
    nz3 = (float)(stencil[19] - stencilNextZ[9]);
    len3 = (float)sqrt(nx3 * nx3 + ny * ny + nz3 * nz3);
    normals[3].x = nx3 / len3;
    normals[3].y = ny / len3;
    normals[3].z = nz3 / len3;
    /* Lighting LOD state 2: corner normals valid (16-bit and/or). */
    tile->flags = (int16_t)((tile->flags & 0xFFFC) | 2);
}

//----- (004D0D89) --------------------------------------------------------
int __cdecl tileLight_HarvestUnusedCNorm_4D0D89(void)
{
    int slotIdx;
    struct tileCache_Tile *tile;

    tile = &tileCache_Pool_704034[tileCache_Pool_704034[3].next];
    while ( tileLight_CNormFreeTop_70402C < 10u )
    {
        /* Tail sentinel (slot 4): nothing evictable left. */
        if ( tile->slotId == 4 )
            return 0;
        if ( (tile->compChildNext == 0xFFFF || tile->compParentRef != 0xFFFF)
          && (tile->flags & 0x40) == 0
          && tile->cnormSlots[0] )
        {
            /* The zero test precedes the i < 5 test, so a full set of five
             * reads cnormSlots[5] (the flags word) once before stopping. */
            for ( slotIdx = 0; tile->cnormSlots[slotIdx] && slotIdx < 5; ++slotIdx )
            {
                tileLight_CNormFreeStack_70400C[tileLight_CNormFreeTop_70402C++] = tile->cnormSlots[slotIdx];
                tile->cnormSlots[slotIdx] = 0;
            }
            /* Lighting LOD state 3 (8-bit or on the low byte, 16-bit store). */
            tile->flags = (int16_t)(tile->flags | 3);
        }
        tile = &tileCache_Pool_704034[tile->next];
    }
    return 1;
}

//----- (004D0EBA) --------------------------------------------------------
void __cdecl tileLight_CalcMidNormals_4D0EBA(struct tileCache_Tile *tile, struct world_hmap *hmap)
{
    int8_t *stencilNextZ;
    int8_t *stencilPrevZ;
    int8_t *stencilNextX;
    int8_t *stencilPrevX;
    int8_t *stencil;
    float nx0, nx1, nx2, nx3, nx4;
    struct math_vec3 *normals;
    float len0, len1, len2, len3, len4;
    int cellIndex;
    float nz0, nz1, nz2, nz3, nz4;
    float ny;

    cellIndex = hmap->gridWidth * tile->tileZ + tile->tileX;
    stencil = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    ny = 256.0f / hmap->vScale;
    /* Lazily take a 5-vector block into slot 1; on failure return with the LOD state unchanged. */
    if ( !tile->cnormSlots[1] )
    {
        if ( !tileLight_CNormFreeTop_70402C && !tileLight_HarvestUnusedCNorm_4D0D89() )
            return;
        tile->cnormSlots[1] = tileLight_CNormFreeStack_70400C[--tileLight_CNormFreeTop_70402C];
    }
    normals = &tileLight_CNormPool_704024[tile->cnormSlots[1]];
    if ( tile->tileX <= 0 )
        stencilPrevX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevX = hmap->cells[hmap->words[cellIndex - 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileX >= hmap->gridWidth - 1 )
        stencilNextX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextX = hmap->cells[hmap->words[cellIndex + 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ <= 0 )
        stencilPrevZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevZ = hmap->cells[hmap->words[cellIndex - hmap->gridWidth] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ >= hmap->gridHeight - 1 )
        stencilNextZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextZ = hmap->cells[hmap->words[hmap->gridWidth + cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    /* slot1[0..4] = vertices (2,0) (0,2) (2,2) (4,2) (2,4). */
    nx0 = (float)(stencil[1] - stencil[3]);
    nz0 = (float)(stencilPrevZ[17] - stencil[7]);
    len0 = (float)sqrt(nx0 * nx0 + ny * ny + nz0 * nz0);
    normals->x = nx0 / len0;
    normals->y = ny / len0;
    normals->z = nz0 / len0;
    nx1 = (float)(stencilPrevX[13] - stencil[11]);
    nz1 = (float)(stencil[5] - stencil[15]);
    len1 = (float)sqrt(nx1 * nx1 + ny * ny + nz1 * nz1);
    normals[1].x = nx1 / len1;
    normals[1].y = ny / len1;
    normals[1].z = nz1 / len1;
    nx2 = (float)(stencil[11] - stencil[13]);
    nz2 = (float)(stencil[7] - stencil[17]);
    len2 = (float)sqrt(nx2 * nx2 + ny * ny + nz2 * nz2);
    normals[2].x = nx2 / len2;
    normals[2].y = ny / len2;
    normals[2].z = nz2 / len2;
    nx3 = (float)(stencil[13] - stencilNextX[11]);
    nz3 = (float)(stencil[9] - stencil[19]);
    len3 = (float)sqrt(nx3 * nx3 + ny * ny + nz3 * nz3);
    normals[3].x = nx3 / len3;
    normals[3].y = ny / len3;
    normals[3].z = nz3 / len3;
    nx4 = (float)(stencil[21] - stencil[23]);
    nz4 = (float)(stencil[17] - stencilNextZ[7]);
    len4 = (float)sqrt(nx4 * nx4 + ny * ny + nz4 * nz4);
    normals[4].x = nx4 / len4;
    normals[4].y = ny / len4;
    normals[4].z = nz4 / len4;
    /* Lighting LOD state 1: midpoint normals valid (8-bit and/or on the low
     * byte, 16-bit store). */
    tile->flags = (int16_t)((tile->flags & 0xFFFC) | 1);
}

//----- (004D139E) --------------------------------------------------------
void __cdecl tileLight_CalcFullNormals_4D139E(struct tileCache_Tile *tile, struct world_hmap *hmap)
{
    int8_t *stencilNextZ;
    int8_t *stencilPrevZ;
    int8_t *stencilNextX;
    int8_t *stencilPrevX;
    int8_t *stencil;
    float nx0, nx1, nx2, nx3, nx4, nx5, nx6, nx7, nx8, nx9, nx10, nx11;
    struct math_vec3 *row1Normals;
    struct math_vec3 *row3Normals;
    struct math_vec3 *oddNormals;
    struct math_vec3 *slot0Normals;
    float len0, len1, len2, len3, len4, len5, len6, len7, len8, len9, len10, len11;
    int cellIndex;
    int col;
    int colB;
    float nz0, nz1, nz2, nz3, nz4, nz5, nz6, nz7, nz8, nz9, nz10, nz11;
    float ny;

    cellIndex = hmap->gridWidth * tile->tileZ + tile->tileX;
    stencil = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    ny = 256.0f / hmap->vScale;
    /* Slots 2, 3, 4 are taken together (3 free blocks needed); slot 0 is NOT
     * checked although slot0[4] is written below. */
    if ( !tile->cnormSlots[2] )
    {
        if ( tileLight_CNormFreeTop_70402C < 3u && !tileLight_HarvestUnusedCNorm_4D0D89() )
            return;
        tile->cnormSlots[2] = tileLight_CNormFreeStack_70400C[--tileLight_CNormFreeTop_70402C];
        tile->cnormSlots[3] = tileLight_CNormFreeStack_70400C[--tileLight_CNormFreeTop_70402C];
        tile->cnormSlots[4] = tileLight_CNormFreeStack_70400C[--tileLight_CNormFreeTop_70402C];
    }
    if ( tile->tileX <= 0 )
        stencilPrevX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevX = hmap->cells[hmap->words[cellIndex - 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileX >= hmap->gridWidth - 1 )
        stencilNextX = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextX = hmap->cells[hmap->words[cellIndex + 1] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ <= 0 )
        stencilPrevZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilPrevZ = hmap->cells[hmap->words[cellIndex - hmap->gridWidth] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    if ( tile->tileZ >= hmap->gridHeight - 1 )
        stencilNextZ = hmap->cells[hmap->words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    else
        stencilNextZ = hmap->cells[hmap->words[hmap->gridWidth + cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    /* slot2[0..4] = row 1: vertices (0,1)..(4,1). */
    row1Normals = &tileLight_CNormPool_704024[tile->cnormSlots[2]];
    nx0 = (float)(stencilPrevX[8] - stencil[6]);
    nz0 = (float)(stencil[0] - stencil[10]);
    len0 = (float)sqrt(nx0 * nx0 + ny * ny + nz0 * nz0);
    row1Normals->x = nx0 / len0;
    row1Normals->y = ny / len0;
    row1Normals->z = nz0 / len0;
    for ( col = 1; col < 4; ++col )
    {
        nx1 = (float)(stencil[col + 4] - stencil[col + 6]);
        nz1 = (float)(stencil[col] - stencil[col + 10]);
        len1 = (float)sqrt(nx1 * nx1 + ny * ny + nz1 * nz1);
        row1Normals[col].x = nx1 / len1;
        row1Normals[col].y = ny / len1;
        row1Normals[col].z = nz1 / len1;
    }
    nx2 = (float)(stencil[8] - stencilNextX[6]);
    nz2 = (float)(stencil[4] - stencil[14]);
    len2 = (float)sqrt(nx2 * nx2 + ny * ny + nz2 * nz2);
    row1Normals[4].x = nx2 / len2;
    row1Normals[4].y = ny / len2;
    row1Normals[4].z = nz2 / len2;
    /* slot3[0..4] = row 3: vertices (0,3)..(4,3). */
    row3Normals = &tileLight_CNormPool_704024[tile->cnormSlots[3]];
    nx3 = (float)(stencilPrevX[18] - stencil[16]);
    nz3 = (float)(stencil[10] - stencil[20]);
    len3 = (float)sqrt(nx3 * nx3 + ny * ny + nz3 * nz3);
    row3Normals->x = nx3 / len3;
    row3Normals->y = ny / len3;
    row3Normals->z = nz3 / len3;
    for ( colB = 1; colB < 4; ++colB )
    {
        nx4 = (float)(stencil[colB + 14] - stencil[colB + 16]);
        nz4 = (float)(stencil[colB + 10] - stencil[colB + 20]);
        len4 = (float)sqrt(nx4 * nx4 + ny * ny + nz4 * nz4);
        row3Normals[colB].x = nx4 / len4;
        row3Normals[colB].y = ny / len4;
        row3Normals[colB].z = nz4 / len4;
    }
    nx5 = (float)(stencil[18] - stencilNextX[16]);
    nz5 = (float)(stencil[14] - stencil[24]);
    len5 = (float)sqrt(nx5 * nx5 + ny * ny + nz5 * nz5);
    row3Normals[4].x = nx5 / len5;
    row3Normals[4].y = ny / len5;
    row3Normals[4].z = nz5 / len5;
    /* slot4[0..4] = vertices (1,0) (3,0) (1,2) (3,2) (1,4). */
    oddNormals = &tileLight_CNormPool_704024[tile->cnormSlots[4]];
    nx6 = (float)(stencil[0] - stencil[2]);
    nz6 = (float)(stencilPrevZ[16] - stencil[6]);
    len6 = (float)sqrt(nx6 * nx6 + ny * ny + nz6 * nz6);
    oddNormals->x = nx6 / len6;
    oddNormals->y = ny / len6;
    oddNormals->z = nz6 / len6;
    nx7 = (float)(stencil[2] - stencil[4]);
    nz7 = (float)(stencilPrevZ[18] - stencil[8]);
    len7 = (float)sqrt(nx7 * nx7 + ny * ny + nz7 * nz7);
    oddNormals[1].x = nx7 / len7;
    oddNormals[1].y = ny / len7;
    oddNormals[1].z = nz7 / len7;
    nx8 = (float)(stencil[10] - stencil[12]);
    nz8 = (float)(stencil[6] - stencil[16]);
    len8 = (float)sqrt(nx8 * nx8 + ny * ny + nz8 * nz8);
    oddNormals[2].x = nx8 / len8;
    oddNormals[2].y = ny / len8;
    oddNormals[2].z = nz8 / len8;
    nx9 = (float)(stencil[12] - stencil[14]);
    nz9 = (float)(stencil[8] - stencil[18]);
    len9 = (float)sqrt(nx9 * nx9 + ny * ny + nz9 * nz9);
    oddNormals[3].x = nx9 / len9;
    oddNormals[3].y = ny / len9;
    oddNormals[3].z = nz9 / len9;
    nx10 = (float)(stencil[20] - stencil[22]);
    nz10 = (float)(stencil[16] - stencilNextZ[6]);
    len10 = (float)sqrt(nx10 * nx10 + ny * ny + nz10 * nz10);
    oddNormals[4].x = nx10 / len10;
    oddNormals[4].y = ny / len10;
    oddNormals[4].z = nz10 / len10;
    /* slot0[4] = vertex (3,4), the last of the 25. Slot 0 is not checked: if
     * it was never allocated this writes pool element 4. */
    slot0Normals = &tileLight_CNormPool_704024[tile->cnormSlots[0]];
    nx11 = (float)(stencil[22] - stencil[24]);
    nz11 = (float)(stencil[18] - stencilNextZ[8]);
    len11 = (float)sqrt(nx11 * nx11 + ny * ny + nz11 * nz11);
    slot0Normals[4].x = nx11 / len11;
    slot0Normals[4].y = ny / len11;
    slot0Normals[4].z = nz11 / len11;
    /* Lighting LOD state 0: all 25 normals valid. */
    tile->flags = (int16_t)(tile->flags & 0xFFFC);
}
