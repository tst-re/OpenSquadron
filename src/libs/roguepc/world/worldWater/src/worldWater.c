/**
 * @file worldWater.c
 * @brief Animated-water heightmap subsystem.
 *
 * Faithful port of world_water.c (D:\Scoundrel\Code\RoguePC\src\world\).
 * Signatures, control flow, struct field order and the x87 float / double
 * intermediates mirror the original binary (built with /arch:IA32).
 */

#include "internal/worldWater_internal.h"

void __cdecl worldWater_LoadLevel_4D8E50(struct world_hmap *hmap, int cellCount)
{
    uint16_t wordValue;
    int shoreWordCount;
    int tileIdx;
    int row;
    struct world_HMapCell *cell;
    struct world_HMapCell *cellTable;
    int cellIdx;
    int wordIdx;
    int col;
    struct l3d_player_start_box *startPosition;

    worldWater_HasWater_652D34 = 0;
    startPosition = (struct l3d_player_start_box *)l3d_FindBoxByName_4CBA48(PLAYER_STARTPOSITION_602A18);
    if ( startPosition && startPosition->waterHeight )
    {
        /* Surface as a stencil value; Y-down: stencil >= threshold is at or below the surface. */
        world_WaterLevelThreshold_703DC0 = 127 - startPosition->waterHeight;
        worldWater_WaveAmplitude_652A48 = (float)startPosition->waterWaveAmplitude;
        /* Amplitude in world units: runtime vScale / 256 = HMP vScale per stencil step. */
        world_WaterToleranceHeight_703DC8 = (float)((double)worldWater_WaveAmplitude_652A48 * hmap->vScale / 256.0);
        /* Raw 32-bit copies (integer moves, no x87 load/store): bit patterns pass unchanged. */
        memcpy(&worldWater_PhaseRateX_652D40, &startPosition->waterPhaseRateX, sizeof(float));
        memcpy(&worldWater_PhaseRateZ_652D44, &startPosition->waterPhaseRateZ, sizeof(float));
        cellIdx = 0;
        cell = hmap->cells;
        while ( cellIdx < cellCount )
        {
            if ( cell->maxHeight < world_WaterLevelThreshold_703DC0 )
            {
                if ( cell->minHeight >= world_WaterLevelThreshold_703DC0 )
                {
                    /* maxHeight < threshold <= minHeight (lowest point): the cell crosses the surface. */
                    cell->flags |= WORLD_HMAPCELL_SHORELINE;
                    cell->minHeight = (int8_t)(int)((double)world_WaterLevelThreshold_703DC0 + worldWater_WaveAmplitude_652A48);
                    worldWater_HasWater_652D34 = 1;
                }
            }
            else
            {
                /* maxHeight (smallest stencil value = highest point) >= threshold: whole cell at or below the surface.
                 * Clamp to the wave band; ftol truncates toward zero, the low byte is stored. */
                cell->flags |= WORLD_HMAPCELL_SUBMERGED;
                cell->maxHeight = (int8_t)(int)((double)world_WaterLevelThreshold_703DC0 - worldWater_WaveAmplitude_652A48);
                cell->minHeight = (int8_t)(int)((double)world_WaterLevelThreshold_703DC0 + worldWater_WaveAmplitude_652A48);
                worldWater_HasWater_652D34 = 1;
            }
            ++cellIdx;
            ++cell;
        }
        cellTable = hmap->cells;
        shoreWordCount = 0;
        for ( wordIdx = 0; wordIdx < hmap->gridHeight * hmap->gridWidth; ++wordIdx )
        {
            if ( (cellTable[hmap->words[wordIdx] & WORLD_HMAPWORD_CELL_INDEX_MASK].flags
                  & (WORLD_HMAPCELL_SUBMERGED | WORLD_HMAPCELL_SHORELINE)) != 0 )
            {
                /* Water marker bit: nothing reads it. */
                wordValue = hmap->words[wordIdx];
                wordValue = (uint16_t)(wordValue | WORLD_HMAPWORD_WATER);
                hmap->words[wordIdx] = wordValue;
                /* Drop the LOD-region bits (set from l3d type 4 / 5 boxes); 16-bit store. */
                hmap->words[wordIdx] &= (uint16_t)~(WORLD_HMAPWORD_HALFSTEP | WORLD_HMAPWORD_SMOOTH);
                /* Counts shoreline grid positions, not unique cells. */
                if ( (cellTable[hmap->words[wordIdx] & WORLD_HMAPWORD_CELL_INDEX_MASK].flags & WORLD_HMAPCELL_SHORELINE) != 0 )
                    ++shoreWordCount;
            }
        }
        if ( shoreWordCount > 0 )
        {
            /* One 5x5 int8 stencil per shoreline grid position; secondary gsys chain, never freed explicitly. */
            worldWater_HmapBuffer_652E58[0] = (char *)gsys_Malloc_5846F0(25 * shoreWordCount, 0);
            if ( !worldWater_HmapBuffer_652E58[0] )
                _assert(HMAP_BUFFER_T_0_NEQ_NULL_602A64, WORLD_WATER_C_602A30, 159);
            worldWater_HmapBuffer_652E58[1] = (char *)gsys_Malloc_5846F0(25 * shoreWordCount, 0);
            if ( !worldWater_HmapBuffer_652E58[1] )
                _assert(HMAP_BUFFER_T_1_NEQ_NULL_602AB4, WORLD_WATER_C_602A80, 161);
        }
        /* Private 4x4 water map: copy of the level map with its own words / cells / omap. */
        memcpy(&worldWater_State_652E70, hmap, 0x58u);
        worldWater_State_652E70.words = worldWater_TileLookup_6528E8;
        worldWater_State_652E70.gridHeight = 4;
        worldWater_State_652E70.gridWidth = 4;
        /* First four world_HMapCell records of the scratch (buffer half 0). */
        worldWater_State_652E70.cells = (struct world_HMapCell *)&worldWater_VertexScratch_652D48;
        worldWater_State_652E70.omap = 0;
        for ( tileIdx = 0; tileIdx < 4; ++tileIdx )
        {
            /* Tile j at (j % 2 + 1, j / 2 + 1); signed % and /. */
            worldWater_Tiles_652A50[tileIdx].tileX = (int16_t)(tileIdx % 2 + 1);
            worldWater_Tiles_652A50[tileIdx].tileZ = (int16_t)(tileIdx / 2 + 1);
            worldWater_Tiles_652A50[tileIdx].draw.lod[0] = 0;
            worldWater_Tiles_652A50[tileIdx].cnormSlots[4] = 0;
            worldWater_Tiles_652A50[tileIdx].cnormSlots[3] = 0;
            worldWater_Tiles_652A50[tileIdx].cnormSlots[2] = 0;
            worldWater_Tiles_652A50[tileIdx].cnormSlots[1] = 0;
            worldWater_Tiles_652A50[tileIdx].cnormSlots[0] = 0;
            worldWater_Tiles_652A50[tileIdx].flags = 0;
            worldWater_Tiles_652A50[tileIdx].mapNodeIdx = 0xFFFF;  /* no map node */
        }
        for ( row = 0; row < 4; ++row )
        {
            /* Cell index 0..3 by column / row parity: tile j uses cell j, neighbours wrap. */
            for ( col = 0; col < 4; ++col )
                worldWater_TileLookup_6528E8[4 * row + col] = (uint16_t)((col + 1) % 2 + 2 * ((row + 1) % 2));
        }
        worldWater_PhaseZ_652A4C = 0.0f;
        worldWater_PhaseX_652D30 = 0.0f;
        worldWater_FrameToggle_652D3C = 0;
        worldWater_MixedTileCount_652D38 = 0;
    }
}

void __cdecl worldWater_StepWaterAnim_4D92A3(float dt)
{
    int rowA;
    int rowB;
    int slotIndex;
    int sampleIndex;
    int8_t *slot0Row;
    int8_t *slot2Row;
    float rowAmplitudeA;
    float rowAmplitudeB;
    float phaseXSample;
    float phaseZSample;
    float phaseZSampleB;
    int8_t *slot1Row;
    int8_t *slot3Row;

    if ( worldWater_HasWater_652D34 )
    {
        worldWater_MixedTileCount_652D38 = 0;
        /* Flip halves: the half built last frame stays intact while this one is rebuilt. */
        worldWater_FrameToggle_652D3C = worldWater_FrameToggle_652D3C == 0;
        /* phase += pi * rate * dt: x87 chain from the float pi, one fstp to float; never wrapped. */
        worldWater_PhaseX_652D30 = (float)((double)3.14159274f * worldWater_PhaseRateX_652D40 * dt + worldWater_PhaseX_652D30);
        worldWater_PhaseZ_652A4C = (float)((double)3.14159274f * worldWater_PhaseRateZ_652D44 * dt + worldWater_PhaseZ_652A4C);
        sampleIndex = 0;
        phaseXSample = worldWater_PhaseX_652D30;
        while ( sampleIndex < 8 )
        {
            /* One wavelength = 8 vertex columns = 2 tiles. */
            worldWater_VertexScratch_652D48.sinLookup[sampleIndex++] = (float)sin(phaseXSample);
            phaseXSample = phaseXSample + 0.78539819f;
        }
        /* Slots 0 / 1 = even-Z row of the 2 x 2 parity block (even / odd X). */
        slot0Row = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][0].stencil[0];
        slot1Row = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][1].stencil[0];
        rowA = 0;
        phaseZSample = worldWater_PhaseZ_652A4C;
        while ( rowA < 5 )
        {
            rowAmplitudeA = (float)(sin(phaseZSample) * worldWater_WaveAmplitude_652A48);
            /* Slot 1 column 4 wraps to sample 0; slot 0 column 0 copies it (X wrap is exact). */
            slot1Row[4] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[0] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            *slot0Row = slot1Row[4];
            slot0Row[1] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[1] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot0Row[2] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[2] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot0Row[3] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[3] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            *slot1Row = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[4] * rowAmplitudeA
                                      + (double)world_WaterLevelThreshold_703DC0);
            /* Slot 0 column 4 = slot 1 column 0 (sample 4): shared edge is exact. */
            slot0Row[4] = *slot1Row;
            slot1Row[1] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[5] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot1Row[2] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[6] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot1Row[3] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[7] * rowAmplitudeA
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot0Row += 5;
            slot1Row += 5;
            ++rowA;
            phaseZSample = phaseZSample + 0.78539819f;
        }
        slot2Row = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][2].stencil[0];
        slot3Row = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][3].stencil[0];
        rowB = 0;
        /* Slots 2 / 3 restart one step back: their row 0 recomputes row 4 of slots 0 / 1; their row 4 is
         * phaseZ + 2 pi, equal to row 0 of slots 0 / 1 only up to float rounding (Z seam). */
        phaseZSampleB = phaseZSample - 0.78539819f;
        while ( rowB < 5 )
        {
            rowAmplitudeB = (float)(sin(phaseZSampleB) * worldWater_WaveAmplitude_652A48);
            slot3Row[4] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[0] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            *slot2Row = slot3Row[4];
            slot2Row[1] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[1] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot2Row[2] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[2] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot2Row[3] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[3] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            *slot3Row = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[4] * rowAmplitudeB
                                      + (double)world_WaterLevelThreshold_703DC0);
            slot2Row[4] = *slot3Row;
            slot3Row[1] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[5] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot3Row[2] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[6] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot3Row[3] = (int8_t)(int)((double)worldWater_VertexScratch_652D48.sinLookup[7] * rowAmplitudeB
                                        + (double)world_WaterLevelThreshold_703DC0);
            slot2Row += 5;
            slot3Row += 5;
            ++rowB;
            phaseZSampleB = phaseZSampleB + 0.78539819f;
        }
        /* Private map: cells = the 4 cells of this half (words = TileLookup, 4 x 4 grid, period 2). */
        worldWater_State_652E70.cells = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C];
        for ( slotIndex = 0; slotIndex < 4; ++slotIndex )
        {
            worldWater_Tiles_652A50[slotIndex].heights =
                (char *)worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][slotIndex].stencil[0];
            /* The slot sits at (1..2, 1..2) of the private map, so its -1 / +1 neighbours are the other slots. */
            tileLight_CalcCornerNormals_4D0920(&worldWater_Tiles_652A50[slotIndex], &worldWater_State_652E70);
            tileLight_CalcMidNormals_4D0EBA(&worldWater_Tiles_652A50[slotIndex], &worldWater_State_652E70);
            tileLight_CalcFullNormals_4D139E(&worldWater_Tiles_652A50[slotIndex], &worldWater_State_652E70);
            /* Reads world_hmap_703FA0.omap at the slot's tileX / tileZ (1..2), not at a visible tile. */
            tileLight_FinalizeTileLighting_4D1D3B(&worldWater_Tiles_652A50[slotIndex]);
            /* Same marker tileLight_ShadeTile_4D3205 writes after a relight. */
            worldWater_Tiles_652A50[slotIndex].vertexColor[0].a = 1;
        }
    }
}

void __cdecl worldWater_BuildTileStencil_4D9713(struct tileCache_Tile *tile)
{
    int8_t mergedHeight;
    char *composite;
    int vertex;
    int8_t *terrainHeights;
    int8_t *waterHeights;
    int slotIndex;

    if ( (tile->flags & 0x40) != 0 )
    {
        slotIndex = (tile->tileX & 1) + 2 * (tile->tileZ & 1);
        /* Pure water: share this frame's slot heights. */
        tile->heights = (char *)worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][slotIndex].stencil[0];
        /* Share the slot's 5 CNORM blocks (tileCache eviction clears them for 0x40 tiles without freeing). */
        tile->cnormSlots[0] = worldWater_Tiles_652A50[slotIndex].cnormSlots[0];
        tile->cnormSlots[1] = worldWater_Tiles_652A50[slotIndex].cnormSlots[1];
        tile->cnormSlots[2] = worldWater_Tiles_652A50[slotIndex].cnormSlots[2];
        tile->cnormSlots[3] = worldWater_Tiles_652A50[slotIndex].cnormSlots[3];
        tile->cnormSlots[4] = worldWater_Tiles_652A50[slotIndex].cnormSlots[4];
    }
    else
    {
        /* Partly under water: next 25-byte block of this frame's half; no capacity check. */
        composite = &worldWater_HmapBuffer_652E58[worldWater_FrameToggle_652D3C][25 * worldWater_MixedTileCount_652D38];
        /* Terrain stencil of the tile's own cell. */
        terrainHeights = world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * tile->tileZ + tile->tileX]
                                                 & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
        /* Animated slot heights at the same parity position. */
        waterHeights = worldWater_VertexScratch_652D48.cells[worldWater_FrameToggle_652D3C][2 * (tile->tileZ & 1)
                                                                                          + (tile->tileX & 1)].stencil[0];
        for ( vertex = 0; vertex < 25; ++vertex )
        {
            if ( terrainHeights[vertex] < world_WaterLevelThreshold_703DC0 )
                mergedHeight = terrainHeights[vertex];
            else
                mergedHeight = waterHeights[vertex];
            /* Y-down: terrain vertex above the water (y < level) kept, otherwise the water height. */
            composite[vertex] = (char)mergedHeight;
        }
        /* Heights valid for this frame only (StepWaterAnim resets MixedTileCount). */
        tile->heights = composite;
        if ( ++worldWater_MixedTileCount_652D38 > worldWater_MixedTileCountPeak_652ECC )
            worldWater_MixedTileCountPeak_652ECC = worldWater_MixedTileCount_652D38;
    }
}

struct hal_color_rgba *__cdecl worldWater_GetTileVertexColors_4D98ED(struct tileCache_Tile *tile)
{
    int vertex;
    struct hal_color_rgba *waterColors;
    int8_t *terrainHeights;

    /* Slot colours at the tile's parity position. */
    waterColors = worldWater_Tiles_652A50[2 * (tile->tileZ & 1) + (tile->tileX & 1)].vertexColor;
    if ( (tile->flags & 0x40) != 0 )
        return worldWater_Tiles_652A50[2 * (tile->tileZ & 1) + (tile->tileX & 1)].vertexColor;
    /* Partly under water: terrain stencil of the tile's own cell. */
    terrainHeights = world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * tile->tileZ + tile->tileX]
                                             & WORLD_HMAPWORD_CELL_INDEX_MASK].stencil[0];
    for ( vertex = 0; vertex < 25; ++vertex )
    {
        /* Y-down: vertex at or below the water takes the water colour; the overwrite stays in tile->vertexColor. */
        if ( terrainHeights[vertex] >= world_WaterLevelThreshold_703DC0 )
            tile->vertexColor[vertex] = waterColors[vertex];
    }
    tile->vertexColor[0].a = 1;
    return tile->vertexColor;
}

void __cdecl worldWater_ResetAnimatedTextureCount_4D99BC(unsigned int textureCount)
{
    (void)textureCount;
    worldWater_AnimatedTextureCount_652EC8 = 0;
}

void __cdecl worldWater_StepAnimatedTextures_4D9B71(float dt)
{
    uint16_t frameWord;
    uint16_t cachedTextureId;
    struct worldWater_AnimatedTexture *anim;
    uint8_t changedPos[4];
    int changedCount;
    int movedEntry;
    int shiftPos;
    uint16_t newTextureId;
    int orderPos;

    orderPos = 0;
    changedCount = 0;
    while ( orderPos < worldWater_AnimatedTextureCount_652EC8 )
    {
        anim = &worldWater_AnimatedTextures_652908[worldWater_AnimatedTextureOrder_652E60[orderPos]];
        anim->phase = (float)((double)anim->rate * dt + anim->phase);
        /* Alias word 0x8000 | (firstFrameSlot + ftol(phase) % frameCount); signed idiv. */
        frameWord = (uint16_t)(anim->firstFrameSlot + (int)anim->phase % anim->frameCount);
        frameWord = (uint16_t)(frameWord | 0x8000);
        newTextureId = frameWord;
        if ( changedCount < 4 && (world_hmap_703FA0.tcache[anim->tcacheIndex].textureId & 0x4000) != 0 )
        {
            cachedTextureId = world_hmap_703FA0.tcache[anim->tcacheIndex].textureId;
            cachedTextureId = (uint16_t)(cachedTextureId & ~0x4000);
            if ( cachedTextureId != newTextureId )
            {
                /* Order position recorded before any move. */
                changedPos[changedCount++] = (uint8_t)orderPos;
                /* The store drops bit 0x4000. */
                world_hmap_703FA0.tcache[anim->tcacheIndex].textureId = newTextureId;
            }
        }
        ++orderPos;
    }
    for ( orderPos = 0; orderPos < changedCount; ++orderPos )
    {
        /* Positions after the first move are stale: they name the entry that followed the changed one. */
        movedEntry = worldWater_AnimatedTextureOrder_652E60[changedPos[orderPos]];
        for ( shiftPos = changedPos[orderPos]; shiftPos < worldWater_AnimatedTextureCount_652EC8 - 1; ++shiftPos )
            worldWater_AnimatedTextureOrder_652E60[shiftPos] = worldWater_AnimatedTextureOrder_652E60[shiftPos + 1];
        /* Changed entry goes to the end of the order (least recently changed first). */
        worldWater_AnimatedTextureOrder_652E60[shiftPos] = (uint8_t)movedEntry;
    }
}

unsigned int __cdecl worldWater_GetAnimatedTextureFrames_4D9CEB(int index, struct world_HMapTCacheEntry **outFrameTable)
{
    if ( index < 0 || index >= worldWater_AnimatedTextureCount_652EC8 )
        return 0;
    *outFrameTable = worldWater_AnimatedTextures_652908[index].animDataPtr + 3;
    return worldWater_AnimatedTextures_652908[index].frameCount;
}
