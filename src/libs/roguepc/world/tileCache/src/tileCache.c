/**
 * @file tileCache.c
 * @brief Per-level terrain tile cache: pool set-up, lookup / eviction,
 *        out-of-range (composite) tiles, insertion and per-frame ageing.
 *
 * Original source file: tile_cache.c
 * (D:\Scoundrel\Code\RoguePC\src\world\tile_cache.c)
 *
 * Float constants of tile_cache.c (.rdata), written as literals:
 *   tileCache_FloatTwo_5C14F0         2.0f
 *   tileCache_Float256_5C14F4         256.0f
 *   tileCache_InsertWeightHigh_5C14F8 0.8f
 *   tileCache_InsertWeightLow_5C14FC  0.5f
 */

#include <stdint.h>

#include "tileCache/tileCache.h"
#include "internal/tileCache_internal.h"

int             tileCache_MaxTiles_64C734;
tileCache_Tile *tileCache_Pool_704034;

void __cdecl tileCache_Init_4CF5E0(int maxTiles)
{
    int vertexIdx;
    int slotIdx;
    int tileIdx;
    int headIdx;
    int stackIdx;
    tileCache_Tile *poolTile;
    tileCache_Tile *headTile;
    tileCache_Tile *lruHead;
    tileCache_Tile *lruTail;

    tileCache_Pool_704034 = (tileCache_Tile *)gsys_Malloc_5846F0((unsigned int)(184 * maxTiles), 0);
    if ( !tileCache_Pool_704034 )
        gsys_ReportFatalAssert(CACHED_TILES_POOL_NEQ_NULL_602598, TILE_CACHE_C_602564, 82);
    tileCache_MaxTiles_64C734 = maxTiles;
    for ( slotIdx = 0; slotIdx < maxTiles; ++slotIdx )
        tileCache_Pool_704034[slotIdx].slotId = (int16_t)slotIdx;
    for ( tileIdx = 5; tileIdx < maxTiles; ++tileIdx )
    {
        poolTile = &tileCache_Pool_704034[tileIdx];
        poolTile->prev = (uint16_t)(tileIdx - 1);
        poolTile->next = (uint16_t)(tileIdx + 1);
        poolTile->mapNodeIdx = 0xFFFF;
        poolTile->compChildPrev = -1;
        poolTile->compChildNext = 0xFFFFu;
        poolTile->compParentRef = 0xFFFFu;
        poolTile->colors = poolTile->vertexColor;
        poolTile->draw.colorLod = 0;
        poolTile->triSortFlags = 0;
        poolTile->gridSize = 5;
        poolTile->vertexStep = 128;                 /* 0.5 in 8.8 fixed point */
        for ( vertexIdx = 0; vertexIdx < 25; ++vertexIdx )
            poolTile->vertexColor[vertexIdx].a = 0xFF;
        poolTile->cnormSlots[4] = 0;
        poolTile->cnormSlots[3] = 0;
        poolTile->cnormSlots[2] = 0;
        poolTile->cnormSlots[1] = 0;
        poolTile->cnormSlots[0] = 0;
    }
    tileCache_Pool_704034[5].prev = 3;              /* first tile follows the head sentinel */
    tileCache_Pool_704034[maxTiles - 1].next = 4;   /* last tile is followed by the tail sentinel */
    for ( headIdx = 0; headIdx < 3; ++headIdx )
    {
        headTile = &tileCache_Pool_704034[headIdx]; /* age buckets 0..2: empty */
        headTile->next = 0xFFFFu;
        headTile->prev = 0xFFFFu;
        headTile->compChildPrev = -1;
        headTile->compChildNext = 0xFFFFu;
        headTile->compParentRef = 0xFFFFu;
    }
    lruHead = tileCache_Pool_704034 + 3;
    lruHead->next = 5;
    lruHead->prev = 0xFFFFu;
    lruHead->compChildPrev = -1;
    lruHead->compChildNext = 0xFFFFu;
    lruHead->compParentRef = 0xFFFFu;
    lruTail = tileCache_Pool_704034 + 4;
    lruTail->prev = (uint16_t)(maxTiles - 1);
    lruTail->next = 0xFFFFu;
    lruTail->compChildPrev = -1;
    lruTail->compChildNext = 0xFFFFu;
    lruTail->compParentRef = 0xFFFFu;

    tileLight_CNormFreeCapacity_704020 = 2 * maxTiles;
    tileLight_CNormPool_704024 = (struct math_vec3 *)gsys_Malloc_5846F0(
        (unsigned int)(12 * (5 * tileLight_CNormFreeCapacity_704020 + 1)), 0);
    if ( !tileLight_CNormPool_704024 )
        gsys_ReportFatalAssert(CNORM_POOL_NEQ_NULL_6025E8, TILE_CACHE_C_6025B4, 142);
    tileLight_CNormFreeStack_70400C = (uint16_t *)gsys_Malloc_5846F0(
        (unsigned int)(2 * tileLight_CNormFreeCapacity_704020), 0);
    if ( !tileLight_CNormFreeStack_70400C )
        gsys_ReportFatalAssert(CNORM_FREE_NEQ_NULL_602630, TILE_CACHE_C_6025FC, 144);
    for ( stackIdx = 0; stackIdx < tileLight_CNormFreeCapacity_704020; ++stackIdx )
        tileLight_CNormFreeStack_70400C[stackIdx] = (uint16_t)(5 * stackIdx + 1);
    tileLight_CNormFreeTop_70402C = (uint16_t)tileLight_CNormFreeCapacity_704020;

    tileLight_DColBufCount_704010 = maxTiles / 10;
    tileLight_DColBufs_704018[0] = gsys_Malloc_5846F0((unsigned int)(200 * tileLight_DColBufCount_704010), 0);
    if ( !tileLight_DColBufs_704018[0] )
        gsys_ReportFatalAssert(TILE_DCOL_BUFS_0_NEQ_NULL_602678, TILE_CACHE_C_602644, 153);
    tileLight_DColBufs_704018[1] = (char *)tileLight_DColBufs_704018[0] + 100 * tileLight_DColBufCount_704010;
}

void __cdecl tileCache_Shutdown_4CF964(void)
{
    gsys_free_584960(tileCache_Pool_704034);
    gsys_free_584960(tileLight_CNormPool_704024);
    gsys_free_584960(tileLight_CNormFreeStack_70400C);
    gsys_free_584960(tileLight_DColBufs_704018[0]);
}

void __cdecl tileCache_OnLevelReady_4CF997(void)
{
    ;
}

void __cdecl tileCache_OnViewSwitch_4CF99C(void)
{
    ;
}

void __cdecl tileCache_PreShutdown_4CF9A1(void)
{
    ;
}

tileCache_Tile *__cdecl tileCache_LookupOrAcquire_4CF9A6(int tileX, int tileZ, int reuseCached)
{
    struct world_HMapCell *cell;
    uint16_t omapEntry;
    uint16_t prevChild;
    uint16_t nextChild;
    uint16_t ownNode;
    uint16_t slot;
    uint16_t slotWord;
    tileCache_Tile *victim;
    int cellIndex;
    int maxHeight;
    int heightSpan;

    if ( tileX < 0 || tileX >= world_hmap_703FA0.gridWidth || tileZ < 0 || tileZ >= world_hmap_703FA0.gridHeight )
        return tileCache_FindClampedTile_4CFE84(tileX, tileZ);
    cellIndex = world_hmap_703FA0.gridWidth * tileZ + tileX;
    omapEntry = world_hmap_703FA0.omap[cellIndex];
    if ( omapEntry != 0xFFFF && (omapEntry & 0x8000) != 0 && reuseCached )
        return (tileCache_Tile *)world_MapNode_703F8C[omapEntry & 0x7FFF].value;

    /* Present in tile_cache.c: (words & 0x1FFF) can never equal 0xFFFF. */
    if ( (world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK) == 0xFFFF )
        return 0;

    for ( victim = &tileCache_Pool_704034[tileCache_Pool_704034[3].next];
          victim->compChildNext != 0xFFFF && victim->compParentRef == 0xFFFF;
          victim = &tileCache_Pool_704034[victim->next] )
    {
        ;
    }
    if ( (uint16_t)victim->slotId == 4 || world_CurrentMapNode_703DCC == 0xFFFF )
        return 0;

    if ( (uint16_t)victim->mapNodeIdx != 0xFFFF )
    {
        if ( (victim->flags & 0x20) != 0 )
        {
            /* Composite child: shares the parent's map node; leave the child list. */
            prevChild = (uint16_t)victim->compChildPrev;
            if ( prevChild != 0xFFFF )
                tileCache_Pool_704034[prevChild].compChildNext = victim->compChildNext;
            nextChild = victim->compChildNext;
            if ( nextChild != 0xFFFF )
                tileCache_Pool_704034[nextChild].compChildPrev = victim->compChildPrev;
            for ( slot = 0; slot < 5u; ++slot )
                victim->cnormSlots[slot] = 0;
        }
        else
        {
            /* Own map node: unlink it from the cell chain and push it on the free list. */
            ownNode = (uint16_t)victim->mapNodeIdx;
            if ( world_MapNode_703F8C[ownNode].prevIndex == 0xFFFF )
                world_hmap_703FA0.omap[world_hmap_703FA0.gridWidth * victim->tileZ + victim->tileX] =
                    world_MapNode_703F8C[ownNode].nextIndex;
            else
                world_MapNode_703F8C[world_MapNode_703F8C[ownNode].prevIndex].nextIndex =
                    world_MapNode_703F8C[ownNode].nextIndex;
            if ( world_MapNode_703F8C[ownNode].nextIndex != 0xFFFF )
                world_MapNode_703F8C[world_MapNode_703F8C[ownNode].nextIndex].prevIndex =
                    world_MapNode_703F8C[ownNode].prevIndex;
            world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = ownNode;
            world_MapNode_703F8C[ownNode].nextIndex = world_CurrentMapNode_703DCC;
            world_CurrentMapNode_703DCC = ownNode;
            if ( (victim->flags & 0x40) != 0 )
            {
                for ( slot = 0; slot < 5u; ++slot )
                    victim->cnormSlots[slot] = 0;
            }
            else
            {
                /* The loop condition reads the slot word before testing slot < 5, so at
                 * slot == 5 it reads the next word of the tile, flags (+0x14). slotWord
                 * yields that value without indexing past cnormSlots; it cannot change
                 * the outcome, because slot < 5 fails either way. */
                for ( slot = 0; ; ++slot )
                {
                    slotWord = (slot < 5u) ? (uint16_t)victim->cnormSlots[slot] : (uint16_t)victim->flags;
                    if ( slotWord == 0 || slot >= 5u )
                        break;
                    tileLight_CNormFreeStack_70400C[tileLight_CNormFreeTop_70402C] = (uint16_t)victim->cnormSlots[slot];
                    tileLight_CNormFreeTop_70402C = (uint16_t)(tileLight_CNormFreeTop_70402C + 1);
                    victim->cnormSlots[slot] = 0;
                }
            }
        }
        victim->mapNodeIdx = 0xFFFF;
    }
    victim->tileX = (int16_t)tileX;
    victim->tileZ = (int16_t)tileZ;
    cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK];
    /* x87: fild max; fild (min - max); fdiv 2.0f; faddp; fmul vScale; fdiv 256.0f;
     * fdiv 2.0f; one fstp to float. */
    maxHeight = cell->maxHeight;
    heightSpan = cell->minHeight - cell->maxHeight;
    victim->cachedHeight = (float)((((double)maxHeight + (double)heightSpan / 2.0)
                                    * (double)world_hmap_703FA0.vScale) / 256.0 / 2.0);
    victim->flags = 3;
    return victim;
}

tileCache_Tile *__cdecl tileCache_FindClampedTile_4CFE84(int tileX, int tileZ)
{
    uint16_t childSlot;
    uint16_t omapEntry;
    int clampX;
    int clampZ;
    tileCache_Tile *parent;
    tileCache_Tile *child;

    if ( tileX >= 0 )
    {
        if ( tileX < world_hmap_703FA0.gridWidth )
        {
            if ( tileZ >= 0 )
            {
                clampX = (tileX < 0) ? 0
                       : (tileX < world_hmap_703FA0.gridWidth) ? tileX : world_hmap_703FA0.gridWidth - 1;
                clampZ = world_hmap_703FA0.gridHeight - 1;
            }
            else
            {
                clampX = (tileX < 0) ? 0
                       : (tileX < world_hmap_703FA0.gridWidth) ? tileX : world_hmap_703FA0.gridWidth - 1;
                clampZ = 0;
            }
        }
        else
        {
            clampX = world_hmap_703FA0.gridWidth - 1;
            clampZ = (tileZ < 0) ? 0
                   : (tileZ < world_hmap_703FA0.gridHeight) ? tileZ : world_hmap_703FA0.gridHeight - 1;
        }
    }
    else
    {
        clampX = 0;
        clampZ = (tileZ < 0) ? 0
               : (tileZ < world_hmap_703FA0.gridHeight) ? tileZ : world_hmap_703FA0.gridHeight - 1;
    }

    omapEntry = world_hmap_703FA0.omap[world_hmap_703FA0.gridWidth * clampZ + clampX];
    if ( omapEntry == 0xFFFF || (omapEntry & 0x8000) == 0 )
    {
        parent = tileCache_LookupOrAcquire_4CF9A6(clampX, clampZ, 1);
        if ( !parent )
            return 0;
        tileCache_InsertTile_4D01CA(parent, 1.0f);
        return tileCache_FindClampedTile_4CFE84(tileX, tileZ);
    }

    child = (tileCache_Tile *)world_MapNode_703F8C[omapEntry & 0x7FFF].value;
    parent = child;
    for ( childSlot = child->compChildNext; childSlot != 0xFFFF; childSlot = child->compChildNext )
    {
        child = &tileCache_Pool_704034[childSlot];
        if ( child->tileX == tileX && child->tileZ == tileZ )
            break;
    }
    if ( childSlot == 0xFFFF )
    {
        tileCache_InsertTile_4D01CA(parent, 1.0f);
        child = tileCache_LookupOrAcquire_4CF9A6(clampX, clampZ, 0);
        if ( !child )
            return 0;
        child->tileX = (int16_t)tileX;
        child->tileZ = (int16_t)tileZ;
        /* The EXE ORs the low byte of flags only (or cl, 20h); same value. */
        child->flags = (int16_t)((uint16_t)child->flags | 0x20u);
        child->compChildNext = parent->compChildNext;
        if ( child->compChildNext != 0xFFFF )
            tileCache_Pool_704034[parent->compChildNext].compChildPrev = child->slotId;
        child->compParentRef = (uint16_t)parent->slotId;
        child->compChildPrev = (int16_t)child->compParentRef;
        parent->compChildNext = (uint16_t)child->slotId;
    }
    return child;
}

void __cdecl tileCache_InsertTile_4D01CA(tileCache_Tile *tile, float weight)
{
    struct world_HMapCell *cell;
    struct world_HMapTCacheEntry *tcache;
    uint16_t freeNext;
    uint16_t freePrev;
    uint16_t nodeIdx;
    uint16_t tcacheWord;
    tileCache_Tile *parent;
    int cellIndex;

    /* fcomp + test ah, 1: an unordered compare (NaN) counts as "below". */
    if ( !(weight >= 0.8f || (tile->prev != 3 && weight >= 0.5f)) )
        return;

    if ( (uint16_t)tile->mapNodeIdx == 0xFFFF )
    {
        cellIndex = world_hmap_703FA0.gridWidth * tile->tileZ + tile->tileX;
        nodeIdx = world_CurrentMapNode_703DCC;
        tileCache_Pool_704034[tile->next].prev = tile->prev;
        tileCache_Pool_704034[tile->prev].next = tile->next;
        tile->next = tileCache_Pool_704034[0].next;
        if ( tile->next != 0xFFFF )
            tileCache_Pool_704034[tile->next].prev = (uint16_t)tile->slotId;
        tile->prev = 0;
        tileCache_Pool_704034[0].next = (uint16_t)tile->slotId;
        if ( (tile->flags & 0x20) != 0 )
        {
            /* Composite child: parent's map node and edge cell. */
            parent = &tileCache_Pool_704034[tile->compParentRef];
            cellIndex = world_hmap_703FA0.gridWidth * parent->tileZ + parent->tileX;
            tile->mapNodeIdx = parent->mapNodeIdx;
            tileCache_InsertTile_4D01CA(parent, 1.0f);
        }
        else
        {
            tile->compParentRef = 0xFFFFu;
            tile->compChildNext = 0xFFFFu;
            tile->compChildPrev = -1;
            /* Pop the free-list head (generic unlink). */
            freeNext = world_MapNode_703F8C[nodeIdx].nextIndex;
            if ( freeNext != 0xFFFF )
                world_MapNode_703F8C[freeNext].prevIndex = world_MapNode_703F8C[nodeIdx].prevIndex;
            freePrev = world_MapNode_703F8C[nodeIdx].prevIndex;
            if ( freePrev == 0xFFFF )
                world_CurrentMapNode_703DCC = world_MapNode_703F8C[nodeIdx].nextIndex;
            else
                world_MapNode_703F8C[freePrev].nextIndex = world_MapNode_703F8C[nodeIdx].nextIndex;
            /* The node becomes the head of the cell chain. */
            world_MapNode_703F8C[nodeIdx].nextIndex = world_hmap_703FA0.omap[cellIndex];
            if ( world_MapNode_703F8C[nodeIdx].nextIndex != 0xFFFF )
                world_MapNode_703F8C[world_hmap_703FA0.omap[cellIndex]].prevIndex = nodeIdx;
            world_MapNode_703F8C[nodeIdx].prevIndex = 0xFFFFu;
            world_MapNode_703F8C[nodeIdx].kind = 0;
            world_MapNode_703F8C[nodeIdx].cellIndex = (uint16_t)cellIndex;
            world_hmap_703FA0.omap[cellIndex] = (uint16_t)(nodeIdx | 0x8000u);
            world_MapNode_703F8C[nodeIdx].value = tile;
            tile->mapNodeIdx = (uint16_t)nodeIdx;
        }
        cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_CELL_INDEX_MASK];
        /* The EXE ORs the low byte of flags only (or dl / cl / al); same values. */
        if ( (world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_SMOOTH) != 0 )
            tile->flags = (int16_t)((uint16_t)tile->flags | 0x04u);
        if ( (world_hmap_703FA0.words[cellIndex] & WORLD_HMAPWORD_HALFSTEP) != 0 )
            tile->flags = (int16_t)((uint16_t)tile->flags | 0x08u);
        if ( (cell->flags & WORLD_HMAPCELL_SUBMERGED) != 0 )
            tile->flags = (int16_t)((uint16_t)tile->flags | 0x40u);   /* water */
        if ( (cell->flags & WORLD_HMAPCELL_SHORELINE) != 0 )
            tile->flags = (int16_t)((uint16_t)tile->flags | 0x80u);   /* partly under water */
        tile->draw.lod[4] = 0;
        tile->draw.lod[3] = 0;
        tile->draw.lod[2] = 0;
        tile->draw.lod[1] = 0;
        tile->draw.lod[0] = 0;
        tile->draw.morph[4] = 0;
        tile->draw.morph[3] = 0;
        tile->draw.morph[2] = 0;
        tile->draw.morph[1] = 0;
        tile->draw.morph[0] = 0;
        tile->heights = &cell->stencil[0][0];
        tile->vertexColor[0].a = 1;
        tile->materialId = 0;
        tile->textureSlot = (int16_t)cell->textureSlot;
    }
    else
    {
        if ( tile->next != 0xFFFF )
            tileCache_Pool_704034[tile->next].prev = tile->prev;
        tileCache_Pool_704034[tile->prev].next = tile->next;
        tile->next = tileCache_Pool_704034[0].next;
        if ( tile->next != 0xFFFF )
            tileCache_Pool_704034[tile->next].prev = (uint16_t)tile->slotId;
        tile->prev = 0;
        tileCache_Pool_704034[0].next = (uint16_t)tile->slotId;
        if ( (tile->flags & 0x20) != 0 )
            tileCache_InsertTile_4D01CA(&tileCache_Pool_704034[tile->compParentRef], 1.0f);
    }

    if ( (uint16_t)tile->textureSlot != 0xFFFF )
    {
        /* The EXE addresses tcache as an array of u16 words: textureId of entry e
         * is word 2e, materialId word 2e | 1. The word index is kept in 16 bits,
         * so textureSlot >= 0x8000 wraps to entry textureSlot & 0x7FFF. */
        tcache = world_hmap_703FA0.tcache;
        tcacheWord = (uint16_t)((uint16_t)tile->textureSlot << 1);
        if ( (tcache[tcacheWord >> 1].textureId & 0x8000) != 0 )
            tcacheWord = (uint16_t)((tcache[tcacheWord >> 1].textureId & 0x7FFF) << 1);
        tile->materialId = (int16_t)tcache[tcacheWord >> 1].materialId;
    }
}

void __cdecl tileCache_AdvanceAgeBuckets_4D079B(void)
{
    uint16_t chainCur;
    int ageIdx;

    chainCur = tileCache_Pool_704034[2].next;
    if ( chainCur != 0xFFFF )
    {
        tileCache_Pool_704034[chainCur].prev = tileCache_Pool_704034[4].prev;
        tileCache_Pool_704034[tileCache_Pool_704034[4].prev].next = chainCur;
        while ( tileCache_Pool_704034[chainCur].next != 0xFFFF )
            chainCur = tileCache_Pool_704034[chainCur].next;
        tileCache_Pool_704034[chainCur].next = 4;
        tileCache_Pool_704034[4].prev = chainCur;
    }
    for ( ageIdx = 2; ageIdx > 0; --ageIdx )
    {
        tileCache_Pool_704034[ageIdx].next = tileCache_Pool_704034[ageIdx - 1].next;
        if ( tileCache_Pool_704034[ageIdx].next != 0xFFFF )
            tileCache_Pool_704034[tileCache_Pool_704034[ageIdx].next].prev = (uint16_t)ageIdx;
    }
    tileCache_Pool_704034[0].next = 0xFFFFu;
}
